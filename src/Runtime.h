// Small native ABI shared by the normal scheduler, navigation and queue observers.
#pragma once

#include <cstddef>
#include "Bindings.h"
#include "Chat.h"
#include "WavePolicy.h"

namespace nws {
// UE4's 16-byte array and eight-byte weak UObject handle.
template<class T> struct Array { T* data{}; int32_t count{}, max{}; };
struct Weak { int32_t index{-1}; int32_t serial{}; };
static_assert(sizeof(Array<void*>) == 16 && sizeof(Weak) == 8);

// Windows x64 passes twelve-byte vectors by address.
using ProjectFn = bool (*)(void*, uint8_t, uint8_t, const Vec*, float, Vec*);
using ConnectedFn = bool (*)(void*, uint8_t, uint8_t, const Vec*, const Vec*);
using AliveFn = bool (*)(void*);
using ComponentTick = void (*)(void*, float, int32_t, void*);

// Stable values shared between detours. All gameplay state belongs to the game thread.
extern const unsigned char* imageBase;
extern size_t imageSize;
extern ProjectFn stockProject, stockCenter;
extern ConnectedFn stockConnected;
extern AliveFn stockAlive;

// Read a verified native layout without aliasing or alignment assumptions.
template<class T> inline T Read(const void* owner, size_t offset) noexcept {
    T value{};
    std::memcpy(&value, static_cast<const unsigned char*>(owner) + offset, sizeof(value));
    return value;
}

// Invoke a reviewed engine entry within the accepted image.
template<class Fn> inline Fn Native(uint32_t rva) noexcept { return reinterpret_cast<Fn>(imageBase + rva); }

// Verify game-thread ownership and process lifecycle before touching native state.
bool OnGameThread() noexcept;

// Compare a detour's native caller to its single reviewed return site.
inline bool From(const void* returnAddress, uint32_t rva) noexcept { return returnAddress == imageBase + rva; }

// Write concise lifecycle and wave diagnostics beside the installed DLL.
void Log(const char* format, ...) noexcept;

// Initialize the optional local system-message route and post a final repair result.
void InitChat(const game::pe::Image& image, uintptr_t base) noexcept;
void PostChat(void* world, ChatResult result) noexcept;

// Mark geometric sources so logs distinguish ordinary, player-side and rim recoveries.
enum class Source : uint8_t { Stock, Player, ShieldInside, ShieldOutside, ShieldRim, Direct };

// Support stock four-player teams and reasonable custom lobby sizes without heap work.
inline constexpr size_t PlayerLimit = 16, AnchorLimit = 16;
struct Pawn { void* object{}; Vec position{}; };
struct Anchor { Vec position{}; Source source{}; };
struct Shield { void* object{}; Vec center{}; float radius{}; };

// Scoped to the original tick from its difficulty sample through its interval sample.
struct Attempt {
    void* manager{};
    void* world{};
    uint64_t wave{};
    int32_t difficulty{};
    int32_t number{};
    std::array<Pawn, PlayerLimit> pawns{};
    std::array<Anchor, AnchorLimit> anchors{};
    std::array<Shield, PlayerLimit> shields{};
    size_t pawnCount{}, anchorCount{}, shieldCount{};
    int32_t queued{}, refineAttempts{}, refineFallbacks{};
    Vec center{}, midpoint{};
    float searchRadius{};
    const wchar_t* chatFailure{};
    Source source{Source::Stock};
    bool started{}, deferred{}, downed{}, scannedAnchors{}, projectionCall{}, projected{};
    bool usedAnchor{}, stockConnection{}, lastAttempt{}, directSearched{}, directReady{}, chosen{};
};

// Enumerate the stock possessed dwarf pawns and use real downed pawns only when nobody is alive.
void CollectPawns(Attempt& attempt) noexcept;

// Provide an alternative projected origin only when the stock team projection fails.
bool RecoverProjection(Attempt& attempt, void* pathfinder, const Vec* origin, float radius, Vec* out) noexcept;

// Record the stock connection and allow the center hook to qualify any fallback.
bool RecoverConnection(Attempt& attempt, void* pathfinder, const Vec* player, const Vec* origin) noexcept;

// Try validated recovery anchors when the stock natural-wave center fails.
bool RecoverCenter(Attempt& attempt, void* pathfinder, const Vec* origin, float radius, Vec* out) noexcept;

// Save pre-blocker player-side anchors for an actual shield activation.
void RememberShieldSide(void* blocker) noexcept;

// Drop old anchors on match or world retirement.
void ClearShieldSides() noexcept;

// Return a stable name for a center source in the test log.
const char* SourceName(Source source) noexcept;

// Match the stock call stack between a normal batch and the natural-wave timer.
bool NormalTrace(uint32_t leafReturn) noexcept;

// Expose the current natural attempt to synchronous queue diagnostics.
extern thread_local Attempt* currentAttempt;

// Observe queue appends and lifecycle through entry points disjoint from other mods' factory hooks.
void* ObserveConstructor(void* slot, const void* source) noexcept;
void ObserveQueueTick(void* owner, float delta, int32_t tick, void* tickFunction) noexcept;
void ClearQueue(void* world) noexcept;
bool ArmWaveNotice(uint64_t wave, const wchar_t* repair) noexcept;
using ConstructorFn = void* (*)(void*, const void*);
extern ConstructorFn stockConstructor;
extern ComponentTick stockQueueTick;
} // namespace nws

// MASM gateways preserve the native register context at the two factory sites.
extern "C" {
    extern uintptr_t NwfPrepareReturn, NwfSuccessReturn;
    extern void* NwfPrepareTrampoline;
    extern void* NwfSuccessTrampoline;
    void NwfPrepareGateway();
    void NwfSuccessGateway();
    void NwfOnPrepare(void* owner, const void* slot) noexcept;
    void NwfOnSuccess(void* owner, const void* slot) noexcept;
}
