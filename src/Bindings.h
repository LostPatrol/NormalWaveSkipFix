// Audited Windows Steam Season 07 addresses and field layouts for the native fix.
#pragma once

#include "GameBindingResolver.h"

namespace nws::game {
namespace pe = ewi::bindings;

// Identify the reviewed PE before any engine memory is accessed.
inline constexpr uint32_t Build = 27284476, TimeStamp = 0x6b1a7457, ImageSize = 0x6c16000;
// User-facing version reported by the DLL and matched by the package script.
inline constexpr char Version[] = "0.2.0";

// Look up the game's local MessagingSubSystem and append its native system-message struct.
inline constexpr uint32_t MessagingClass = 0x1b84da0, GameInstanceSubsystem = 0x3a98100, AppendChat = 0x16b7af0;
// EChatMessageType::ES_Game renders through the chat HUD's game-message format.
inline constexpr uint8_t GameChatType = 1;

// Keep detour entries separate from Enemy Wave Indicator's reviewed spans.
inline constexpr uint32_t WaveTick = 0x166d2f0, WeightedChoice = 0x1a00e40, PlayerAlive = 0x1542450;
// The stock projection, reachability gate, and final center selection.
inline constexpr uint32_t Project = 0x3f936c0, Connected = 0x3f995d0, Center = 0x3f81b20;
// Match teardown discards pending scheduling and outstanding queue diagnostics.
inline constexpr uint32_t MatchEnded = 0x16586b0;
// Observe accepted requests and both outcomes of the factory without detouring it.
inline constexpr uint32_t QueueConstructor = 0x15deb60, QueueTick = 0x161a5d0;
inline constexpr uint32_t FactoryPrepare = 0x164af90, FactorySucceeded = 0x1afdf20;
// Observe per-enemy spawn-position refinement, including use of its stock fallback.
inline constexpr uint32_t RefineSpawn = 0x3f81e70;

// Native return sites delimit one stock normal attempt and its nested queries.
inline constexpr uint32_t DifficultyReturn = 0x166d6e9, IntervalReturn = 0x166d704;
inline constexpr uint32_t AliveReturn = 0x1668e81, ProjectReturn = 0x166934e;
inline constexpr uint32_t ConnectedReturn = 0x16693d8, CenterReturn = 0x1669413;
// Verify actual appends and correlate the subsequent result with the correct queue slot.
inline constexpr uint32_t ConstructReturn = 0x1611863, PrepareReturn = 0x161ab4f, SucceededReturn = 0x161abba;
// Two stock batch paths refine and enqueue a spawn.
inline constexpr uint32_t RefineReturns[] = {0x1a05265, 0x1a05410};
inline constexpr uint32_t EnqueueReturns[] = {0x1a0529c, 0x1a05449};
// Direct return chain from the batch to the original normal-wave tick.
inline constexpr uint32_t NormalParents[] = {0x1a05686, 0x1a04c2d, 0x1a04cc8, 0x1669464, 0x166d6f8};

// Read the active World's role, registered controller array and stock class metadata.
inline constexpr uint32_t GetNetMode = 0x3b24a60, ControllerArrayEntry = 0x3b20e60;
inline constexpr uint32_t ResolveWeak = 0x1fd28f0, PlayerClass = 0x1bc96e0, PlayerDown = 0x1542500;
// Resolve shield instances by class and verify local geometry with the stock physics sweep.
inline constexpr uint32_t ShieldClass = 0x1c1f4f0, SweepObjects = 0x377d630;
// Cache player-side geometry before a stock shield registers its blocker.
inline constexpr uint32_t ShieldActivate = 0x198d140, MakeWeak = 0x1fcff00, GameStateClass = 0x1ae8100;
// Unreal initializes these scalars together on the game thread.
inline constexpr uint32_t GameThreadId = 0x63aa5f8, ThreadInitialized = 0x63aa608;
// Unreal's ENetMode values run from standalone through client.
inline constexpr int32_t FirstAuthorityMode = 0, LastAuthorityMode = 2;

// UActorComponent world, player-controller list and pawn/root transforms.
inline constexpr size_t World = 0xa8, Controllers = 0x1c0, ControllerPawn = 0x250;
inline constexpr size_t RootComponent = 0x130, RootPosition = 0x1d0;
// UObject's UStruct base chain used by the native PlayerCharacter type check.
inline constexpr size_t ObjectClass = 0x10, BaseChain = 0x30, BaseChainDepth = 0x38;
// APlayerCharacter stores overlapped shields as weak actor references.
inline constexpr size_t ActiveShields = 0x990, GeneratorRadius = 0x258;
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
    {"player alive", PlayerAlive, "4883ec28488b81300d00004885c0740980b8"},
    {"player down", PlayerDown, "488b81300d00004885c0740d0fb680b80000003c010f94c0c3"},
    {"project", Project, "807918004d8bd10f84f9000000"},
    {"connected", Connected, "807918000f84b70000000fb6c2450f"},
    {"center", Center, "4883ec48488b442478f30f1044247048"},
    {"match ended", MatchEnded, "41564883ec3048895c24484c"},
    {"queue constructor", QueueConstructor, "48895c241048896c2418565741564883ec20"},
    {"queue tick", QueueTick, "48895c242055565741544157488dac2430ffffff"},
    {"factory preparation", FactoryPrepare, "48895c2410574883ec50488bfa488bd945"},
    {"factory success", FactorySucceeded, "4c8bdc4881ec88000000488b05b72484"},
    {"spawn refinement", RefineSpawn, "48895c24084889742410574883ec4080"},
    {"world net mode", GetNetMode, "40534881ec90000000488bd9488b49384885c9"},
    {"controller array", ControllerArrayEntry, "488d81c0010000c7420800000000488902488bc2c3"},
    {"resolve weak", ResolveWeak, "448b41044585c0744e8b0185c07848"},
    {"player class", PlayerClass, "4c8bdc4881ec88000000488b057f1e7804"},
    {"shield class", ShieldClass, "4c8bdc4881ec88000000488b05df087304"},
    {"activate shield obstacle", ShieldActivate, "48895c2418564883ec40488b81a8000000"},
    {"weak actor assignment", MakeWeak, "40534883ec20488bd94885d2741a8b520c8911"},
    {"cave navigator location", 0x16692dd, "488b9f280400004885db7518"},
    {"pathfinder location/readiness", 0x1669312, "488b8b0807000080791800"},
    {"sphere sweep", SweepObjects, "48895c242055565741544155415641574881ecf0000000"},
    {"shield overlap array", 0x153816c, "488b999009000048638198090000"},
    {"possessed pawn", 0x1668e4a, "488b98500200004885db7459e8850856"},
    {"class base chain", 0x1668e5f, "4c8d4030486340383b42387f"},
    {"pawn translation", 0x1668f4b, "0f1088d0010000"},
    {"raw midpoint and projection radius", 0x1669323, "f30f10459c488d442460f30f58057743fe0248894424284c8d4d90"},
    {"stock center radius", 0x16693e0, "f30f10459c488d442440f30f58057ed86c03"},
    {"project result", ProjectReturn, "84c00f8421010000"},
    {"connectivity result", ConnectedReturn, "84c00f8497000000"},
    {"center result", CenterReturn, "84c0746033d2"},
    {"spawn manager", 0x166d52c, "488b83280100004885c00f84d701000080bb"},
    {"normal pause/timer", 0x166d57e, "80bb1101000000741d83bb48010000007514f30f108338010000f30f5cc6f30f118338010000"},
    {"normal timer due condition", 0x166d6cb, "0f2fb338010000723f80bb11010000007436"},
    {"normal timer write", IntervalReturn, "660f6ec00f5bc0f30f118338010000"},
    {"factory condition", 0x161ab96, "4c8d4640488bd34c8d4d58488bc8e857d517024c8bf84885c00f84740200"},
    {"queue removal", 0x161ae83, "8d42ff498bcc4189442408e86d0fffff"},
    {"queue addition", 0x161182f, "8987c80100003b87cc010000"},
    {"descriptor and transform", 0x15debe3, "488943280f1046300f1143300f1046400f1143400f104e500f114b500f1046"},
    {"game thread globals", 0x859a5e, "ff1594bdd703498bcf4488359a0bb5058905840bb505"},
};

// A verified five-byte call must resolve to its matching native entry.
struct Call { uint32_t returnRva; uint32_t target; };
inline constexpr Call Calls[] = {
    {DifficultyReturn, WeightedChoice}, {IntervalReturn, WeightedChoice}, {AliveReturn, PlayerAlive},
    {ProjectReturn, Project}, {ConnectedReturn, Connected}, {CenterReturn, Center},
    {ConstructReturn, QueueConstructor}, {PrepareReturn, FactoryPrepare}, {SucceededReturn, FactorySucceeded},
    {RefineReturns[0], RefineSpawn}, {RefineReturns[1], RefineSpawn},
    {EnqueueReturns[0], 0x16113f0}, {EnqueueReturns[1], 0x16113f0},
    {NormalParents[0], 0x1a04cd0}, {NormalParents[1], 0x1a05520}, {NormalParents[2], 0x1a04990},
    {NormalParents[3], 0x1a04ca0}, {NormalParents[4], 0x1668db0},
    {0x3c1cebb, SweepObjects},
};

// Verify message lookup, copying and dispatch independently from gameplay hooks.
inline bool ValidateChat(const pe::Image& image, uintptr_t pointerBase) noexcept {
    constexpr Window chatWindows[] = {
        {"messaging class", MessagingClass, "4c8bdc4881ec88000000488b0587297c04"},
        {"game instance subsystem", GameInstanceSubsystem, "48895c2408574883ec20488bda4885c97467"},
        {"chat append and copy", AppendChat, "48895c24104889742418574881ec8000000048634140488bf94883c1484c8d044049c1e0054903c8e8b393ffff"},
        {"chat string and sender layout", 0x16b0ed8, "488b02488bf2488901488bf90fb642084883c2108841084883c110e8d8dd1aff0fb64620488d5628488d4f28884720e8c4dd1aff"},
        {"chat delegate broadcast", 0x16b7bb6, "488d4f30488d542420e87cce21ff"},
    };
    for (const auto& window : chatWindows) {
        pe::Bytes bytes{};
        if (!pe::parseBytes(window.bytes, bytes, false) ||
            !pe::sectionSpan(image, window.rva, bytes.size, pe::Executable) ||
            !pe::matches(image, window.rva, bytes)) return false;
    }
    uint64_t enumName{}, enumValue{};
    return pe::read(image, 0x50524b8, enumName) && enumName >= pointerBase &&
        enumName - pointerBase < image.size &&
        pe::named(image, static_cast<uint32_t>(enumName - pointerBase), "EChatMessageType::ES_Game") &&
        pe::read(image, 0x50524c0, enumValue) && enumValue == GameChatType;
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
    if (!pe::read(image, 0x511ece0, radiusName) || radiusName < pointerBase ||
        radiusName - pointerBase >= image.size ||
        !pe::named(image, static_cast<uint32_t>(radiusName - pointerBase), "GeneratorRadius") ||
        !pe::read(image, 0x511ece0 + 0x24, radiusOffset) || radiusOffset != GeneratorRadius) return "shield radius";
    if (!pe::sectionSpan(image, GameThreadId, sizeof(uint32_t), pe::Readable, pe::Executable) ||
        !pe::sectionSpan(image, ThreadInitialized, 1, pe::Readable, pe::Executable)) return "game thread";
    return nullptr;
}
} // namespace nws::game
