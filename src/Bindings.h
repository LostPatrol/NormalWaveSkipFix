// Audited Windows Steam Season 07 addresses and field layouts for the native fix.
#pragma once

#include "GameBindingResolver.h"

namespace nws::game {
namespace pe = ewi::bindings;

// Identify the reviewed PE before any engine memory is accessed.
inline constexpr uint32_t Build = 27111607, TimeStamp = 0x6b1133cf, ImageSize = 0x6c11000;
// User-facing version reported by the DLL and matched by the package script.
inline constexpr char Version[] = "0.1.1";

// Look up the game's local MessagingSubSystem and append its native system-message struct.
inline constexpr uint32_t MessagingClass = 0x1b825c0, GameInstanceSubsystem = 0x3a93d60, AppendChat = 0x16b6860;
// EChatMessageType::ES_Game renders through the chat HUD's game-message format.
inline constexpr uint8_t GameChatType = 1;

// Keep detour entries separate from Enemy Wave Indicator's reviewed spans.
inline constexpr uint32_t WaveTick = 0x166c2b0, WeightedChoice = 0x19fed50, PlayerAlive = 0x1541d00;
// The stock projection, reachability gate, and final center selection.
inline constexpr uint32_t Project = 0x3f8f340, Connected = 0x3f95250, Center = 0x3f7d7a0;
// Match teardown discards pending scheduling and outstanding queue diagnostics.
inline constexpr uint32_t MatchEnded = 0x16577d0;
// Observe accepted requests and both outcomes of the factory without detouring it.
inline constexpr uint32_t QueueConstructor = 0x15ddd60, QueueTick = 0x1619800;
inline constexpr uint32_t FactoryPrepare = 0x164a0b0, FactorySucceeded = 0x1afbaf0;
// Observe per-enemy spawn-position refinement, including use of its stock fallback.
inline constexpr uint32_t RefineSpawn = 0x3f7daf0;

// Native return sites delimit one stock normal attempt and its nested queries.
inline constexpr uint32_t DifficultyReturn = 0x166c6a9, IntervalReturn = 0x166c6c4;
inline constexpr uint32_t AliveReturn = 0x1667e41, ProjectReturn = 0x166830e;
inline constexpr uint32_t ConnectedReturn = 0x1668398, CenterReturn = 0x16683d3;
// Verify actual appends and correlate the subsequent result with the correct queue slot.
inline constexpr uint32_t ConstructReturn = 0x1610a93, PrepareReturn = 0x1619d7f, SucceededReturn = 0x1619dea;
// Two stock batch paths refine and enqueue a spawn.
inline constexpr uint32_t RefineReturns[] = {0x1a03175, 0x1a03320};
inline constexpr uint32_t EnqueueReturns[] = {0x1a031ac, 0x1a03359};
// Direct return chain from the batch to the original normal-wave tick.
inline constexpr uint32_t NormalParents[] = {0x1a03596, 0x1a02b3d, 0x1a02bd8, 0x1668424, 0x166c6b8};

// Read the active World's role, registered controller array and stock class metadata.
inline constexpr uint32_t GetNetMode = 0x3b206c0, ControllerArrayEntry = 0x3b1cac0;
inline constexpr uint32_t ResolveWeak = 0x1fce4c0, PlayerClass = 0x1bc6ef0, PlayerDown = 0x1541db0;
// Resolve shield instances by class and verify local geometry with the stock physics sweep.
inline constexpr uint32_t ShieldClass = 0x1c1cb10, SweepObjects = 0x3779290;
// Cache player-side geometry before a stock shield registers its blocker.
inline constexpr uint32_t ShieldActivate = 0x198b980, MakeWeak = 0x1fcbad0, GameStateClass = 0x1ae5d60;
// Unreal initializes these scalars together on the game thread.
inline constexpr uint32_t GameThreadId = 0x63a5338, ThreadInitialized = 0x63a5348;
// Unreal's ENetMode values run from standalone through client.
inline constexpr int32_t FirstAuthorityMode = 0, LastAuthorityMode = 2;

// UActorComponent world, player-controller list and pawn/root transforms.
inline constexpr size_t World = 0xa8, Controllers = 0x1c0, ControllerPawn = 0x250;
inline constexpr size_t RootComponent = 0x130, RootPosition = 0x1d0;
// UObject's UStruct base chain used by the native PlayerCharacter type check.
inline constexpr size_t ObjectClass = 0x10, BaseChain = 0x30, BaseChainDepth = 0x38;
// APlayerCharacter stores overlapped shields as weak actor references.
inline constexpr size_t ActiveShields = 0x988, GeneratorRadius = 0x258;
// Verify shield component ownership and follow the stock cave's Pathfinder chain.
inline constexpr size_t ComponentOwner = 0xa0, GameState = 0x120, CaveNavigation = 0x428;
inline constexpr size_t Pathfinder = 0x708, PathfinderReady = 0x18;

// Stock manager state used to cancel, pause and resume a pending natural wave.
inline constexpr size_t SpawnManager = 0x128, WavesStarted = 0x130, NormalEnabled = 0x111;
inline constexpr size_t NormalTime = 0x138, NormalBlockers = 0x148, SpawningEnabled = 0xe8;
// Queue slot layout and the stock cap counters used only for diagnostic snapshots.
inline constexpr size_t Queue = 0x1c0, SlotSize = 0x80, Descriptor = 0x28, Delay = 0x74, SpawnCategory = 0x140;
// Category 2 bypasses the ordinary capacity counters in the stock queue loop.
inline constexpr size_t ActiveCounts[] = {0x108, 0xf8, 0, 0x178};
inline constexpr size_t CapacityLimits[] = {0x194, 0x190, 0, 0x198};

// Unmodified instruction windows prove entries, data operands and observed return behavior.
struct Window { const char* name; uint32_t rva; const char* bytes; };
inline constexpr Window Windows[] = {
    {"wave tick", WaveTick, "405356574883ec600f29742440"},
    {"weighted choice", WeightedChoice, "40534883ec4048634108488bd9"},
    {"player alive", PlayerAlive, "4883ec28488b81180d00004885c0740980b8"},
    {"player down", PlayerDown, "488b81180d00004885c0740d0fb680b80000003c010f94c0c3"},
    {"project", Project, "807918004d8bd10f84f9000000"},
    {"connected", Connected, "807918000f84b70000000fb6c2450f"},
    {"center", Center, "4883ec48488b442478f30f1044247048"},
    {"match ended", MatchEnded, "41564883ec3048895c24484c"},
    {"queue constructor", QueueConstructor, "48895c241048896c2418565741564883ec20"},
    {"queue tick", QueueTick, "48895c242055565741544157488dac2430ffffff"},
    {"factory preparation", FactoryPrepare, "48895c2410574883ec50488bfa488bd945"},
    {"factory success", FactorySucceeded, "4c8bdc4881ec88000000488b0527f683"},
    {"spawn refinement", RefineSpawn, "48895c24084889742410574883ec4080"},
    {"world net mode", GetNetMode, "40534881ec90000000488bd9488b49384885c9"},
    {"controller array", ControllerArrayEntry, "488d81c0010000c7420800000000488902488bc2c3"},
    {"resolve weak", ResolveWeak, "448b41044585c0744e8b0185c07848"},
    {"player class", PlayerClass, "4c8bdc4881ec88000000488b057ff37704"},
    {"shield class", ShieldClass, "4c8bdc4881ec88000000488b05cfdf7204"},
    {"activate shield obstacle", ShieldActivate, "48895c2418564883ec40488b81a8000000"},
    {"weak actor assignment", MakeWeak, "40534883ec20488bd94885d2741a8b520c8911"},
    {"cave navigator location", 0x166829d, "488b9f280400004885db7518"},
    {"pathfinder location/readiness", 0x16682d2, "488b8b0807000080791800"},
    {"sphere sweep", SweepObjects, "48895c242055565741544155415641574881ecf0000000"},
    {"shield overlap array", 0x15379cc, "488b998809000048638190090000"},
    {"possessed pawn", 0x1667e0a, "488b98500200004885db7459e8d5f055"},
    {"class base chain", 0x1667e1f, "4c8d4030486340383b42387f"},
    {"pawn translation", 0x1667f0b, "0f1088d0010000"},
    {"project result", ProjectReturn, "84c00f8421010000"},
    {"connectivity result", ConnectedReturn, "84c00f8497000000"},
    {"center result", CenterReturn, "84c0746033d2"},
    {"spawn manager", 0x166c4ec, "488b83280100004885c00f84d701000080bb"},
    {"normal pause/timer", 0x166c53e, "80bb1101000000741d83bb48010000007514f30f108338010000f30f5cc6f30f118338010000"},
    {"normal timer write", IntervalReturn, "660f6ec00f5bc0f30f118338010000"},
    {"factory condition", 0x1619dc6, "4c8d4640488bd34c8d4d58488bc8e8879f17024c8bf84885c00f84740200"},
    {"queue removal", 0x161a0b3, "8d42ff498bcc4189442408e85d0fffff"},
    {"queue addition", 0x1610a5f, "8987c80100003b87cc010000"},
    {"descriptor and transform", 0x15ddde3, "488943280f1046300f1143300f1046400f1143400f104e500f114b500f1046"},
    {"game thread globals", 0x85995e, "ff15947ed703498bcf448835dab9b4058905c4b9b405"},
};

// A verified five-byte call must resolve to its matching native entry.
struct Call { uint32_t returnRva; uint32_t target; };
inline constexpr Call Calls[] = {
    {DifficultyReturn, WeightedChoice}, {IntervalReturn, WeightedChoice}, {AliveReturn, PlayerAlive},
    {ProjectReturn, Project}, {ConnectedReturn, Connected}, {CenterReturn, Center},
    {ConstructReturn, QueueConstructor}, {PrepareReturn, FactoryPrepare}, {SucceededReturn, FactorySucceeded},
    {RefineReturns[0], RefineSpawn}, {RefineReturns[1], RefineSpawn},
    {EnqueueReturns[0], 0x1610620}, {EnqueueReturns[1], 0x1610620},
    {NormalParents[0], 0x1a02be0}, {NormalParents[1], 0x1a03430}, {NormalParents[2], 0x1a028a0},
    {NormalParents[3], 0x1a02bb0}, {NormalParents[4], 0x1667d70},
    {0x3c18b3b, SweepObjects},
};

// Verify message lookup, copying and dispatch independently from gameplay hooks.
inline bool ValidateChat(const pe::Image& image, uintptr_t pointerBase) noexcept {
    constexpr Window chatWindows[] = {
        {"messaging class", MessagingClass, "4c8bdc4881ec88000000488b0577fe7b04"},
        {"game instance subsystem", GameInstanceSubsystem, "48895c2408574883ec20488bda4885c97467"},
        {"chat append and copy", AppendChat, "48895c24104889742418574881ec8000000048634140488bf94883c1484c8d044049c1e0054903c8e8b393ffff"},
        {"chat string and sender layout", 0x16afc48, "488b02488bf2488901488bf90fb642084883c2108841084883c110e868ef1aff0fb64620488d5628488d4f28884720e854ef1aff"},
        {"chat delegate broadcast", 0x16b6926, "488d4f30488d542420e80ce021ff"},
    };
    for (const auto& window : chatWindows) {
        pe::Bytes bytes{};
        if (!pe::parseBytes(window.bytes, bytes, false) ||
            !pe::sectionSpan(image, window.rva, bytes.size, pe::Executable) ||
            !pe::matches(image, window.rva, bytes)) return false;
    }
    uint64_t enumName{}, enumValue{};
    return pe::read(image, 0x504de98, enumName) && enumName >= pointerBase &&
        enumName - pointerBase < image.size &&
        pe::named(image, static_cast<uint32_t>(enumName - pointerBase), "EChatMessageType::ES_Game") &&
        pe::read(image, 0x504dea0, enumValue) && enumValue == GameChatType;
}

// Match the supported PE and all code/field relationships before installing hooks.
inline const char* Validate(const pe::Image& image, uintptr_t pointerBase) noexcept {
    uint32_t nt{}, stamp{};
    if (image.size != ImageSize || !pe::read(image, 0x3c, nt) ||
        !pe::read(image, nt + 8, stamp) || stamp != TimeStamp) return "unsupported_game_version";
    for (const auto& window : Windows) {
        pe::Bytes bytes{};
        if (!pe::parseBytes(window.bytes, bytes, false) ||
            !pe::sectionSpan(image, window.rva, bytes.size, pe::Executable) ||
            !pe::matches(image, window.rva, bytes)) return window.name;
    }
    for (const auto& call : Calls) {
        uint8_t opcode{};
        int32_t displacement{};
        uint32_t target{};
        if (!pe::read(image, call.returnRva - 5, opcode) || opcode != 0xe8 ||
            !pe::read(image, call.returnRva - 4, displacement) ||
            !pe::relative(call.returnRva, displacement, target) || target != call.target) return "call_target";
    }
    uint64_t radiusName{};
    uint32_t radiusOffset{};
    if (!pe::read(image, 0x511a6a0, radiusName) || radiusName < pointerBase ||
        radiusName - pointerBase >= image.size ||
        !pe::named(image, static_cast<uint32_t>(radiusName - pointerBase), "GeneratorRadius") ||
        !pe::read(image, 0x511a6a0 + 0x24, radiusOffset) || radiusOffset != GeneratorRadius) return "shield radius";
    if (!pe::sectionSpan(image, GameThreadId, sizeof(uint32_t), pe::Readable, pe::Executable) ||
        !pe::sectionSpan(image, ThreadInitialized, 1, pe::Readable, pe::Executable)) return "game thread";
    return nullptr;
}
} // namespace nws::game
