// Reuse stock wave queries with local, terrain-checked recovery anchors.
#include "Runtime.h"

#include <algorithm>

namespace nws {
namespace {
using GetClass = void* (*)();
using ResolveWeak = void* (*)(const Weak*);
using AssignWeak = void (*)(Weak*, const void*);
using GetNetMode = int32_t (*)(void*);
struct Color { float r{}, g{}, b{}, a{}; };
using Sweep = bool (*)(void*, Vec, Vec, float, const Array<uint8_t>&, bool,
    const Array<void*>&, uint8_t, void*, bool, Color, Color, float);

// A local fallback tests a traversable corridor close to the active shield.
constexpr float RimMargin = 135.0f, ProjectionDrift = 160.0f, OutsideMargin = 15.0f;
// Sweep above the candidate surface and test for actual cave support along the approach.
constexpr float Clearance = 35.0f, SurfaceLift = 65.0f, SupportDepth = 260.0f;
// UE4 ObjectTypeQuery1 maps to WorldStatic. The stock EnergyShield is WorldDynamic.
constexpr uint8_t WorldStaticObject = 0, NoDebugDraw = 0;
// Cache a small number of live shield identities without retaining game objects.
constexpr size_t ShieldHistory = 24;
// Ground rim seeds are tried in eight directions and at the participant's actual altitude.
constexpr Vec Directions[] = {
    {1, 0, 0}, {0.707107f, 0.707107f, 0}, {0, 1, 0}, {-0.707107f, 0.707107f, 0},
    {-1, 0, 0}, {-0.707107f, -0.707107f, 0}, {0, -1, 0}, {0.707107f, -0.707107f, 0},
};

struct RecordedSide { Weak pawn; Vec position; };
struct ShieldSnapshot {
    void* world{};
    Weak shield;
    std::array<RecordedSide, PlayerLimit> sides{};
    size_t count{};
};
std::array<ShieldSnapshot, ShieldHistory> snapshots{};
size_t nextSnapshot{};

// Check a live object's stock class hierarchy with the same chain layout as the scheduler.
bool IsA(const void* object, const void* base) noexcept {
    const auto* type = object ? Read<void*>(object, game::ObjectClass) : nullptr;
    if (!type || !base) return false;
    const auto depth = Read<int32_t>(base, game::BaseChainDepth);
    const auto* chain = Read<const void**>(type, game::BaseChain);
    return depth >= 0 && depth <= Read<int32_t>(type, game::BaseChainDepth) && chain &&
        chain[depth] == static_cast<const unsigned char*>(base) + game::BaseChain;
}

// Read the same root position used by the stock wave geometry.
bool Position(const void* actor, Vec& result) noexcept {
    const auto* root = actor ? Read<void*>(actor, game::RootComponent) : nullptr;
    if (!root) return false;
    result = Read<Vec>(root, game::RootPosition);
    return Valid(result);
}

// Load the scale of an actual stock shield, including radius upgrades.
bool ReadShield(void* actor, Shield& result) noexcept {
    if (!IsA(actor, Native<GetClass>(game::ShieldClass)()) || !Position(actor, result.center)) return false;
    result.object = actor;
    result.radius = Read<float>(actor, game::GeneratorRadius);
    return std::isfinite(result.radius) && result.radius > 0.0f;
}

// Test whether a point is within the shield volume or its query tolerance.
bool InShield(Vec point, const Shield& shield, float margin = 0.0f) noexcept {
    const float radius = shield.radius + margin;
    return DistanceSquared(point, shield.center) <= radius * radius;
}

// Resolve shield overlaps using the stock player's current weak references.
void GatherShields(Attempt& attempt) noexcept {
    const auto resolve = Native<ResolveWeak>(game::ResolveWeak);
    for (size_t i = 0; i < attempt.pawnCount; ++i) {
        const Pawn& pawn = attempt.pawns[i];
        const auto array = Read<Array<Weak>>(pawn.object, game::ActiveShields);
        if (!array.data || array.count < 0 || array.count > array.max) continue;
        for (int32_t j = 0; j < array.count && attempt.shieldCount < attempt.shields.size(); ++j) {
            auto* actor = resolve(&array.data[j]);
            if (!actor) continue;
            const auto end = attempt.shields.begin() + attempt.shieldCount;
            if (std::find_if(attempt.shields.begin(), end, [actor](const Shield& s) {
                return s.object == actor;
            }) != end) continue;
            Shield shield;
            if (ReadShield(actor, shield) && InShield(pawn.position, shield, Clearance))
                attempt.shields[attempt.shieldCount++] = shield;
        }
    }
}

// Sweep only static cave geometry. The hit record is POD and the caller supplies its storage.
bool TerrainHit(void* world, Vec start, Vec end) noexcept {
    uint8_t object = WorldStaticObject;
    const Array<uint8_t> types{&object, 1, 1};
    const Array<void*> ignored{};
    alignas(16) unsigned char hit[256]{};
    return Native<Sweep>(game::SweepObjects)(world, start, end, Clearance, types, true,
        ignored, NoDebugDraw, hit, false, {}, {}, 0.0f);
}

// Reject a nearby node across solid terrain, or a shortcut across an unsupported gap.
bool TunnelApproach(void* world, Vec pawn, Vec surface) noexcept {
    surface.z += SurfaceLift;
    if (TerrainHit(world, pawn, surface)) return false;
    const Vec middle{(pawn.x + surface.x) * 0.5f, (pawn.y + surface.y) * 0.5f, (pawn.z + surface.z) * 0.5f};
    return TerrainHit(world, middle, {middle.x, middle.y, middle.z - SupportDepth}) &&
        TerrainHit(world, surface, {surface.x, surface.y, surface.z - SupportDepth});
}

// Query the current mode-1 graph for a stable nearby navigation point.
bool ProjectNear(void* nav, Vec input, float range, Vec& output) noexcept {
    return Valid(input) && stockProject(nav, ProjectionMode, PathSize, &input, range, &output) && Valid(output);
}

// Compare reachability using the original normal-wave connectivity primitive.
bool Connects(void* nav, const Vec& from, const Vec& to) noexcept {
    return stockConnected(nav, ProjectionMode, PathSize, &from, &to);
}

// Use a shield rim only if the projected node stays close to the intended seed.
bool RimPoint(Attempt& attempt, void* nav, const Pawn& player, Vec seed, Vec& point) noexcept {
    if (!ProjectNear(nav, seed, ProjectionDrift, point) ||
        DistanceSquared(seed, point) > ProjectionDrift * ProjectionDrift) return false;
    for (size_t j = 0; j < attempt.shieldCount; ++j)
        if (InShield(point, attempt.shields[j], OutsideMargin)) return false;
    return TunnelApproach(attempt.world, player.position, point);
}

// Keep spatially distinct, verified search anchors in their original priority order.
void AddAnchor(Attempt& attempt, void* nav, Vec point, Source source, bool onePerRegion = false) noexcept {
    if (attempt.anchorCount == attempt.anchors.size()) return;
    for (size_t j = 0; j < attempt.anchorCount; ++j) {
        const Anchor& anchor = attempt.anchors[j];
        if (DistanceSquared(anchor.position, point) < Clearance * Clearance ||
            (onePerRegion && Connects(nav, anchor.position, point))) return;
    }
    attempt.anchors[attempt.anchorCount++] = {point, source};
}

// Verify saved points against the current terrain and graph before assigning a player-side label.
void AddRecordedSides(Attempt& attempt, void* nav, const Shield& shield) noexcept {
    const auto resolve = Native<ResolveWeak>(game::ResolveWeak);
    for (const auto& record : snapshots) {
        if (record.world != attempt.world || resolve(&record.shield) != shield.object) continue;
        for (size_t i = 0; i < record.count; ++i) {
            const auto* pawn = resolve(&record.sides[i].pawn);
            for (size_t j = 0; pawn && j < attempt.pawnCount; ++j) {
                const auto& player = attempt.pawns[j];
                Vec point{};
                if (player.object == pawn && InShield(player.position, shield, Clearance) &&
                    RimPoint(attempt, nav, player, record.sides[i].position, point))
                    AddAnchor(attempt, nav, point, Source::ShieldInside);
            }
        }
        break;
    }
}

// Assess a region by native connectivity to the verified player-side anchor.
Source RimSource(const Attempt& attempt, void* nav, Vec point, size_t firstInside) noexcept {
    bool haveInside = false;
    for (size_t j = firstInside; j < attempt.anchorCount; ++j) {
        if (attempt.anchors[j].source != Source::ShieldInside) continue;
        haveInside = true;
        if (Connects(nav, point, attempt.anchors[j].position)) return Source::ShieldInside;
    }
    return haveInside ? Source::ShieldOutside : Source::ShieldRim;
}

// Build stock player anchors and then cover each terrain-verified edge region.
void BuildAnchors(Attempt& attempt, void* nav) noexcept {
    if (attempt.scannedAnchors) return;
    attempt.scannedAnchors = true;
    GatherShields(attempt);
    for (size_t i = 0; i < attempt.pawnCount; ++i) {
        const Pawn& pawn = attempt.pawns[i];
        const auto end = attempt.shields.begin() + attempt.shieldCount;
        if (std::any_of(attempt.shields.begin(), end, [&pawn](const Shield& shield) {
            return InShield(pawn.position, shield, Clearance);
        })) continue;
        Vec point{};
        if (ProjectNear(nav, pawn.position, PlayerProjection, point) &&
            Connects(nav, pawn.position, point)) AddAnchor(attempt, nav, point, Source::Player);
    }
    for (size_t i = 0; i < attempt.shieldCount; ++i) {
        const auto& shield = attempt.shields[i];
        const size_t firstInside = attempt.anchorCount;
        AddRecordedSides(attempt, nav, shield);
        const float rim = shield.radius + RimMargin;
        for (size_t j = 0; j < attempt.pawnCount; ++j) {
            const Pawn& pawn = attempt.pawns[j];
            if (!InShield(pawn.position, shield, Clearance)) continue;
            for (const Vec dir : Directions) {
                const Vec seed{shield.center.x + dir.x * rim, shield.center.y + dir.y * rim, pawn.position.z};
                Vec point{};
                if (RimPoint(attempt, nav, pawn, seed, point))
                    AddAnchor(attempt, nav, point, RimSource(attempt, nav, point, firstInside), true);
            }
        }
    }
}

// Check a proposed recovered center against the real squad and its selected nav region.
bool FallbackCenter(const Attempt& attempt, void* nav, const Anchor& anchor, float radius, Vec value) noexcept {
    float nearest = std::numeric_limits<float>::infinity();
    for (size_t j = 0; j < attempt.pawnCount; ++j)
        nearest = std::min(nearest, DistanceSquared(attempt.pawns[j].position, value));
    return WithinRecoveryDistance(value, radius, nearest) && Connects(nav, value, anchor.position);
}

// Keep the chosen center and source with this normal attempt for queue attribution.
bool Accept(Attempt& attempt, Vec value, Source source, Vec* out) noexcept {
    attempt.chosen = true;
    attempt.center = value;
    attempt.source = source;
    *out = value;
    return true;
}
} // namespace

// Recover the current set of possessed player pawns without changing their stock state.
void CollectPawns(Attempt& attempt) noexcept {
    const auto* base = Native<GetClass>(game::PlayerClass)();
    const auto controllers = Read<Array<Weak>>(attempt.world, game::Controllers);
    if (!base || !controllers.data || controllers.count < 0 || controllers.count > controllers.max) return;
    std::array<Pawn, PlayerLimit> downed{};
    size_t downedCount = 0;
    const auto resolve = Native<ResolveWeak>(game::ResolveWeak);
    const auto isDown = Native<AliveFn>(game::PlayerDown);
    bool anyAlive = false;
    for (int32_t i = 0; i < controllers.count; ++i) {
        const auto* controller = resolve(&controllers.data[i]);
        auto* pawn = controller ? Read<void*>(controller, game::ControllerPawn) : nullptr;
        if (!IsA(pawn, base)) continue;
        const bool alive = stockAlive(pawn);
        anyAlive = anyAlive || alive;
        Vec location{};
        if (!Position(pawn, location)) continue;
        if (alive && attempt.pawnCount < attempt.pawns.size()) attempt.pawns[attempt.pawnCount++] = {pawn, location};
        if (!alive && downedCount < downed.size() && isDown(pawn)) downed[downedCount++] = {pawn, location};
    }
    if (!anyAlive && downedCount) {
        attempt.downed = true;
        attempt.pawns = downed;
        attempt.pawnCount = downedCount;
    }
}

// Preserve the stock projection on success and use a validated local seed on failure.
bool RecoverProjection(Attempt& attempt, void* nav, const Vec* origin, float radius, Vec* out) noexcept {
    attempt.projectionCall = true;
    if (stockProject(nav, ProjectionMode, PathSize, origin, radius, out) && Valid(*out)) {
        attempt.projected = true;
        return true;
    }
    BuildAnchors(attempt, nav);
    if (!attempt.anchorCount) return false;
    attempt.projected = attempt.usedAnchor = attempt.hasProof = true;
    attempt.proof = attempt.anchors[0];
    *out = attempt.proof.position;
    return true;
}

// Try the other eligible dwarves and the verified shield edges before the final fallback.
bool RecoverConnection(Attempt& attempt, void* nav, const Vec* player, const Vec* origin) noexcept {
    if (stockConnected(nav, ProjectionMode, PathSize, player, origin) || attempt.usedAnchor) return true;
    for (size_t i = 0; i < attempt.pawnCount; ++i) {
        const auto& alternative = attempt.pawns[i].position;
        if (DistanceSquared(*player, alternative) > 0.0f && Connects(nav, alternative, *origin)) {
            attempt.source = Source::Player;
            return true;
        }
    }
    BuildAnchors(attempt, nav);
    for (size_t i = 0; i < attempt.anchorCount; ++i) {
        if (!Connects(nav, attempt.anchors[i].position, *origin)) continue;
        attempt.proof = attempt.anchors[i];
        attempt.hasProof = true;
        return true;
    }
    // A relaxed gate still runs the stock center search and all downstream spawn checks.
    attempt.relaxed = true;
    return true;
}

// Keep one stock dispatch and choose an alternate center only before any enemies are queued.
bool RecoverCenter(Attempt& attempt, void* nav, const Vec* origin, float radius, Vec* out) noexcept {
    Vec initial{};
    const bool found = stockCenter(nav, CenterMode, PathSize, origin, radius, &initial) && Valid(initial);
    if (found && !attempt.relaxed) {
        if (!attempt.hasProof) return Accept(attempt, initial, attempt.source, out);
        if (FallbackCenter(attempt, nav, attempt.proof, radius, initial))
            return Accept(attempt, initial, attempt.proof.source, out);
    }
    BuildAnchors(attempt, nav);
    for (size_t i = 0; i < attempt.anchorCount; ++i) {
        const auto& anchor = attempt.anchors[i];
        if (!attempt.relaxed && DistanceSquared(*origin, anchor.position) == 0.0f) continue;
        Vec candidate{};
        if (stockCenter(nav, CenterMode, PathSize, &anchor.position, radius, &candidate) &&
            FallbackCenter(attempt, nav, anchor, radius, candidate)) return Accept(attempt, candidate, anchor.source, out);
    }
    // Where no shield requires a verified approach, permit the explicitly relaxed stock result.
    if (found && attempt.relaxed && !attempt.shieldCount)
        return Accept(attempt, initial, Source::Relaxed, out);
    return false;
}

// Record real player-side surface points before this shield modifies the cave graph.
void RememberShieldSide(void* blocker) noexcept {
    auto* world = Read<void*>(blocker, game::World);
    auto* actor = Read<void*>(blocker, game::ComponentOwner);
    Shield shield;
    if (!world || !ReadShield(actor, shield) || Native<GetNetMode>(game::GetNetMode)(world) > game::LastAuthorityMode) return;
    auto* state = Read<void*>(world, game::GameState);
    if (!IsA(state, Native<GetClass>(game::GameStateClass)())) return;
    auto* cave = Read<void*>(state, game::CaveNavigation);
    auto* nav = cave ? Read<void*>(cave, game::Pathfinder) : nullptr;
    if (!nav || !Read<uint8_t>(nav, game::PathfinderReady)) return;
    Attempt sample;
    sample.world = world;
    CollectPawns(sample);
    ShieldSnapshot record;
    record.world = world;
    const auto weak = Native<AssignWeak>(game::MakeWeak);
    weak(&record.shield, actor);
    for (size_t i = 0; i < sample.pawnCount; ++i) {
        const Pawn& pawn = sample.pawns[i];
        if (!InShield(pawn.position, shield, Clearance)) continue;
        Vec seed = pawn.position;
        const float x = seed.x - shield.center.x, y = seed.y - shield.center.y;
        const float horizontal = std::sqrt(x*x + y*y);
        if (horizontal > Clearance) {
            const float scale = (shield.radius + RimMargin) / horizontal;
            seed.x = shield.center.x + x * scale;
            seed.y = shield.center.y + y * scale;
        }
        Vec point{};
        if (!ProjectNear(nav, seed, ProjectionDrift, point) || !Connects(nav, pawn.position, point) ||
            !TunnelApproach(world, pawn.position, point)) continue;
        auto& side = record.sides[record.count++];
        weak(&side.pawn, pawn.object);
        side.position = point;
    }
    if (!record.count) return;
    const auto resolve = Native<ResolveWeak>(game::ResolveWeak);
    for (auto& old : snapshots) {
        if (old.world == world && resolve(&old.shield) == actor) {
            old = record;
            return;
        }
    }
    snapshots[nextSnapshot++ % snapshots.size()] = record;
}

// Forget previous-world shield references at lifecycle transitions.
void ClearShieldSides() noexcept {
    snapshots = {};
    nextSnapshot = 0;
}

// Match the log label to the actual proof used for a chosen center.
const char* SourceName(Source source) noexcept {
    switch (source) {
    case Source::Stock: return "stock";
    case Source::Player: return "player";
    case Source::ShieldInside: return "shield_inside";
    case Source::ShieldOutside: return "shield_outside";
    case Source::ShieldRim: return "shield_rim_side_unknown";
    case Source::Relaxed: return "relaxed_connectivity";
    }
    return "unknown";
}
} // namespace nws
