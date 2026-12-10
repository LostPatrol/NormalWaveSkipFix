// Install the host-only natural-wave recovery before the stock wave timer resets.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <intrin.h>
#include <MinHook.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cwchar>

#include "Runtime.h"

namespace nws {
const unsigned char* imageBase{};
size_t imageSize{};
ProjectFn stockProject{}, stockCenter{};
ConnectedFn stockConnected{};
AliveFn stockAlive{};
thread_local Attempt* currentAttempt{};

namespace {
using WeightedChoice = int32_t (*)(const void*);
using ActorEvent = void (*)(void*);
using GetNetMode = int32_t (*)(void*);

// Loader-managed trampoline addresses and the pinned DLL module.
ComponentTick stockWaveTick{};
WeightedChoice stockChoice{};
ActorEvent stockMatchEnded{}, stockShieldActivate{};
ProjectFn stockRefine{};
HINSTANCE module{};
std::atomic_bool enabled{};

// The session log serializes game-thread messages and loader shutdown.
SRWLOCK logLock = SRWLOCK_INIT;
HANDLE logFile = INVALID_HANDLE_VALUE;

// One pending wave belongs to the currently ticking authoritative manager and world.
RetryWindow pending;
void* activeManager{};
void* activeWorld{};
bool matchEnded{};
uint64_t nextWave{};

// Create a new diagnostic log for the current loader session.
void OpenLog() noexcept {
    wchar_t path[MAX_PATH]{};
    const auto length = GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
    if (!length || length >= std::size(path)) return;
    auto* directory = std::wcsrchr(path, L'\\');
    constexpr wchar_t filename[] = L"NormalWaveSkipFix.log";
    if (!directory || static_cast<size_t>(path + std::size(path) - directory - 1) < std::size(filename)) return;
    std::memcpy(directory + 1, filename, sizeof(filename));
    logFile = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

// Follow the stock normal-wave enable conditions for pending recovery.
bool WaveActive(void* manager) noexcept {
    const auto* spawner = Read<void*>(manager, game::SpawnManager);
    return !matchEnded && spawner && Read<uint8_t>(manager, game::NormalEnabled) &&
        Read<uint8_t>(manager, game::WavesStarted) && Read<uint8_t>(spawner, game::SpawningEnabled);
}

// Write the stock timer on the game thread.
void SetNormalTime(void* manager, float interval) noexcept {
    std::memcpy(static_cast<unsigned char*>(manager) + game::NormalTime, &interval, sizeof(interval));
}

// On the same manager, retire a pending attempt and restore its first sampled interval.
void Cancel(void* currentManager, const char* reason) noexcept {
    if (!pending.wave) return;
    const bool sameMission = currentManager && currentManager == activeManager;
    if (sameMission) SetNormalTime(currentManager, static_cast<float>(pending.interval));
    Log("wave=%llu cancelled reason=%s next=%d", static_cast<unsigned long long>(pending.wave), reason, pending.interval);
    pending = {};
    if (sameMission) PostChat(activeWorld, {L"retry", false});
}

// Start tagging a due wave at the stock difficulty sample.
int32_t StartAttempt(const void* bins, Attempt& attempt) noexcept {
    attempt.started = true;
    attempt.wave = pending.wave ? pending.wave : ++nextWave;
    attempt.difficulty = pending.wave ? pending.difficulty : stockChoice(bins);
    attempt.number = pending.attempts + 1;
    attempt.lastAttempt = pending.IsFinalAttempt();
    // A scripted phase can raise the stock block after Tick has decremented the short timer.
    attempt.deferred = pending.wave && Read<int32_t>(attempt.manager, game::NormalBlockers) != 0;
    if (!attempt.deferred) CollectPawns(attempt);
    return attempt.difficulty;
}

// Classify a pre-dispatch failure from the last stock navigation stage reached.
const char* Failure(const Attempt& attempt) noexcept {
    if (!attempt.pawnCount && !attempt.projectionCall) return "no_eligible_pawn";
    if (!attempt.projectionCall) return "pathfinder_unavailable";
    if (!attempt.projected) return "projection_failed";
    return "center_failed";
}

// Name the actual intervention, or the final stage where recovery stopped.
const wchar_t* RepairType(const Attempt& attempt) noexcept {
    if (attempt.directSearched && !attempt.chosen) return L"direct-center";
    if (attempt.shieldCount && !attempt.chosen) return L"shield";
    switch (attempt.source) {
    case Source::Player: return L"player-reference";
    case Source::ShieldInside:
    case Source::ShieldOutside:
    case Source::ShieldRim: return L"shield";
    case Source::Direct: return L"direct-center";
    case Source::Stock: break;
    }
    if (attempt.number > 1) return L"retry";
    if (attempt.downed) return L"downed-player";
    if (attempt.chosen) return nullptr;
    if (!attempt.pawnCount && !attempt.projectionCall) return L"no-eligible-player";
    if (!attempt.projectionCall) return L"pathfinder";
    if (!attempt.projected) return L"projection";
    return L"center";
}

// Reuse the original timer store to schedule a short retry or resume the sampled interval.
int32_t FinishAttempt(const void* bins, Attempt& attempt) noexcept {
    if (attempt.deferred) return RetrySeconds;
    const int32_t normalInterval = pending.wave ? pending.interval : stockChoice(bins);
    const auto wave = static_cast<unsigned long long>(attempt.wave);
    if (attempt.directSearched)
        Log("wave=%llu attempt=%d direct_search midpoint=(%.0f,%.0f,%.0f) radius=%.0f found=%d",
            wave, attempt.number, attempt.midpoint.x, attempt.midpoint.y, attempt.midpoint.z,
            attempt.searchRadius, attempt.directReady);
    const bool dispatched = attempt.chosen || attempt.queued > 0;
    if (dispatched) {
        const char* outcome = attempt.queued ? "dispatched" :
            (attempt.refineAttempts ? "zero_enqueue_after_refinement" : "zero_enqueue_pool_or_submission");
        Log("wave=%llu attempt=%d %s difficulty=%d pawns=%zu downed=%d source=%s shield_count=%zu anchors=%zu "
            "center=(%.0f,%.0f,%.0f) refinement=%d refinement_fallbacks=%d enqueued=%d next=%d",
            wave, attempt.number, outcome, attempt.difficulty, attempt.pawnCount, attempt.downed,
            SourceName(attempt.source), attempt.shieldCount, attempt.anchorCount,
            attempt.center.x, attempt.center.y, attempt.center.z, attempt.refineAttempts,
            attempt.refineFallbacks, attempt.queued, normalInterval);
        if (const auto* repair = RepairType(attempt)) {
            if (!attempt.queued) attempt.chatFailure = repair;
            else if (!ArmWaveNotice(attempt.wave, repair))
                Log("wave=%llu chat_result_untracked", wave);
        }
        pending = {};
        return normalInterval;
    }

    const bool retryable = WaveActive(attempt.manager) && (attempt.pawnCount || attempt.projectionCall);
    if (retryable && !pending.wave) pending = {attempt.wave, attempt.difficulty, normalInterval, 0, 0.0f};
    const char* reason = Failure(attempt);
    if (retryable) {
        pending.attempts = attempt.number;
        if (pending.CanRetry()) {
            Log("wave=%llu attempt=%d retry reason=%s difficulty=%d pawns=%zu downed=%d shields=%zu anchors=%zu elapsed=%.2f next=%d",
                wave, attempt.number, reason, attempt.difficulty, attempt.pawnCount, attempt.downed,
                attempt.shieldCount, attempt.anchorCount, pending.activeTime, RetrySeconds);
            return RetrySeconds;
        }
    }
    Log("wave=%llu attempt=%d skipped reason=%s retryable=%d elapsed=%.2f next=%d",
        wave, attempt.number, reason, retryable, pending.activeTime, normalInterval);
    attempt.chatFailure = RepairType(attempt);
    pending = {};
    return normalInterval;
}

// Arm and settle the attempt only at the two original normal-wave timer call sites.
int32_t OnChoice(const void* bins) noexcept {
    const void* caller = _ReturnAddress();
    auto* attempt = currentAttempt;
    if (!attempt || !OnGameThread()) return stockChoice(bins);
    if (From(caller, game::DifficultyReturn) && !attempt->started && WaveActive(attempt->manager))
        return StartAttempt(bins, *attempt);
    if (From(caller, game::IntervalReturn) && attempt->started) {
        const auto interval = FinishAttempt(bins, *attempt);
        attempt->started = false;
        return interval;
    }
    return stockChoice(bins);
}

// Add actual downed dwarves only to the stock scheduler's all-downed fallback.
bool OnPlayerAlive(void* pawn) noexcept {
    const void* caller = _ReturnAddress();
    const bool alive = stockAlive(pawn);
    const auto* attempt = currentAttempt;
    if (!attempt || !attempt->started || !From(caller, game::AliveReturn)) return alive;
    if (attempt->deferred) return false;
    if (alive || !attempt->downed) return alive;
    const auto end = attempt->pawns.begin() + attempt->pawnCount;
    return std::any_of(attempt->pawns.begin(), end, [pawn](const Pawn& entry) { return entry.object == pawn; });
}

// Use the stock projection first and recover only the normal-wave projection call.
bool OnProject(void* nav, uint8_t mode, uint8_t size, const Vec* origin, float radius, Vec* out) noexcept {
    const void* caller = _ReturnAddress();
    auto* attempt = currentAttempt;
    if (attempt && attempt->started && From(caller, game::ProjectReturn) && mode == ProjectionMode && size == PathSize)
        return RecoverProjection(*attempt, nav, origin, radius, out);
    return stockProject(nav, mode, size, origin, radius, out);
}

// Scope the deferred connectivity decision to the audited natural-wave call.
bool OnConnected(void* nav, uint8_t mode, uint8_t size, const Vec* player, const Vec* origin) noexcept {
    const void* caller = _ReturnAddress();
    auto* attempt = currentAttempt;
    if (attempt && attempt->started && From(caller, game::ConnectedReturn) && mode == ProjectionMode && size == PathSize)
        return RecoverConnection(*attempt, nav, player, origin);
    return stockConnected(nav, mode, size, player, origin);
}

// Let the native scheduler continue exactly once with a successful center.
bool OnCenter(void* nav, uint8_t mode, uint8_t size, const Vec* origin, float radius, Vec* out) noexcept {
    const void* caller = _ReturnAddress();
    auto* attempt = currentAttempt;
    if (attempt && attempt->started && From(caller, game::CenterReturn) && mode == CenterMode && size == PathSize)
        return RecoverCenter(*attempt, nav, origin, radius, out);
    return stockCenter(nav, mode, size, origin, radius, out);
}

// Count the original per-enemy refinement result while preserving its fallback behavior.
bool OnRefine(void* nav, uint8_t mode, uint8_t size, const Vec* origin, float radius, Vec* out) noexcept {
    const auto* caller = _ReturnAddress();
    const bool result = stockRefine(nav, mode, size, origin, radius, out);
    auto* attempt = currentAttempt;
    if (attempt && attempt->started && attempt->chosen) {
        for (const uint32_t site : game::RefineReturns) {
            if (!From(caller, site) || !NormalTrace(site)) continue;
            ++attempt->refineAttempts;
            if (!result) ++attempt->refineFallbacks;
            break;
        }
    }
    return result;
}

// Run the unmodified tick path in a scope for the authoritative current world.
void OnWaveTick(void* manager, float delta, int32_t tick, void* tickFunction) noexcept {
    if (!OnGameThread() || currentAttempt) {
        stockWaveTick(manager, delta, tick, tickFunction);
        return;
    }
    auto* world = Read<void*>(manager, game::World);
    const int32_t role = world ? Native<GetNetMode>(game::GetNetMode)(world) : -1;
    if (role < game::FirstAuthorityMode || role > game::LastAuthorityMode) {
        if (manager == activeManager) Cancel(nullptr, "authority_lost");
        stockWaveTick(manager, delta, tick, tickFunction);
        return;
    }
    if (world != activeWorld || manager != activeManager) {
        Cancel(nullptr, "world_or_manager_changed");
        if (activeWorld && activeWorld != world) {
            ClearQueue(activeWorld);
            ClearShieldSides();
        }
        activeWorld = world;
        activeManager = manager;
        matchEnded = false;
    }
    if (pending.wave) {
        if (!WaveActive(manager)) Cancel(manager, "normal_waves_disabled");
        else {
            const bool paused = Read<int32_t>(manager, game::NormalBlockers) != 0;
            pending.Advance(delta, paused);
            if (pending.DueAtDeadline(paused)) SetNormalTime(manager, 0.0f);
        }
    }
    Attempt attempt;
    attempt.manager = manager;
    attempt.world = world;
    currentAttempt = &attempt;
    stockWaveTick(manager, delta, tick, tickFunction);
    currentAttempt = nullptr;
    if (attempt.chatFailure) PostChat(world, {attempt.chatFailure, false});
}

// Cancel recovery when the stock wave component receives the match-ended event.
void OnMatchEnded(void* manager) noexcept {
    if (OnGameThread() && manager == activeManager) {
        matchEnded = true;
        Cancel(manager, "match_ended");
        ClearQueue(activeWorld);
        ClearShieldSides();
    }
    stockMatchEnded(manager);
}

// Sample the original cave before the stock shield blocker is registered.
void OnShieldActivate(void* blocker) noexcept {
    if (OnGameThread()) RememberShieldSide(blocker);
    stockShieldActivate(blocker);
}

// Queue all detours together and keep the trampoline callable until process exit.
template<class Replacement, class Original>
bool AddHook(uint32_t target, Replacement replacement, Original& original) noexcept {
    auto* start = const_cast<unsigned char*>(imageBase + target);
    auto result = MH_CreateHook(start, reinterpret_cast<void*>(replacement), reinterpret_cast<void**>(&original));
    if (result == MH_OK) result = MH_QueueEnableHook(start);
    if (result == MH_OK) return true;
    Log("hook_prepare_failed rva=%08x result=%d", target, static_cast<int>(result));
    return false;
}

// Validate, queue and enable the profile on Unreal initialization.
void Install() noexcept {
    if (enabled.load(std::memory_order_acquire)) return;
    const auto host = GetModuleHandleW(nullptr);
    MODULEINFO info{};
    game::pe::Image image;
    if (!K32GetModuleInformation(GetCurrentProcess(), host, &info, sizeof(info)) ||
        !game::pe::openImage(info.lpBaseOfDll, info.SizeOfImage, image)) {
        Log("binding_skipped reason=invalid_pe");
        return;
    }
    imageBase = image.base;
    imageSize = image.size;
    const auto base = reinterpret_cast<uintptr_t>(imageBase);
    if (const char* failed = game::Validate(image, base)) {
        Log("binding_skipped reason=%s", failed);
        return;
    }
    InitChat(image, base);
    if (MH_Initialize() != MH_OK) {
        Log("minhook_initialization_failed");
        return;
    }
    NwfPrepareReturn = base + game::PrepareReturn;
    NwfSuccessReturn = base + game::SucceededReturn;
    if (!AddHook(game::WaveTick, &OnWaveTick, stockWaveTick) ||
        !AddHook(game::WeightedChoice, &OnChoice, stockChoice) ||
        !AddHook(game::PlayerAlive, &OnPlayerAlive, stockAlive) ||
        !AddHook(game::Project, &OnProject, stockProject) ||
        !AddHook(game::Connected, &OnConnected, stockConnected) ||
        !AddHook(game::Center, &OnCenter, stockCenter) ||
        !AddHook(game::MatchEnded, &OnMatchEnded, stockMatchEnded) ||
        !AddHook(game::ShieldActivate, &OnShieldActivate, stockShieldActivate) ||
        !AddHook(game::RefineSpawn, &OnRefine, stockRefine) ||
        !AddHook(game::QueueConstructor, &ObserveConstructor, stockConstructor) ||
        !AddHook(game::QueueTick, &ObserveQueueTick, stockQueueTick) ||
        !AddHook(game::FactoryPrepare, &NwfPrepareGateway, NwfPrepareTrampoline) ||
        !AddHook(game::FactorySucceeded, &NwfSuccessGateway, NwfSuccessTrampoline)) {
        MH_Uninitialize();
        return;
    }
    if (const char* failed = game::Validate(image, base)) {
        Log("binding_skipped_before_enable reason=%s", failed);
        MH_Uninitialize();
        return;
    }
    HMODULE pinned{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
        reinterpret_cast<LPCWSTR>(&module), &pinned)) {
        Log("module_pin_failed");
        MH_Uninitialize();
        return;
    }
    const auto result = MH_ApplyQueued();
    if (result != MH_OK) {
        MH_DisableHook(MH_ALL_HOOKS);
        Log("hook_enable_failed result=%d", static_cast<int>(result));
        return;
    }
    enabled.store(true, std::memory_order_release);
    Log("hooks_active version=%s build=%u retry_seconds=%d max_attempts=%d budget_seconds=%.0f",
        game::Version, game::Build, RetrySeconds, MaxAttempts, RetryLimit);
}
} // namespace

// Respect the game's own thread assignment and loader retirement flag.
bool OnGameThread() noexcept {
    return enabled.load(std::memory_order_acquire) && Read<uint8_t>(imageBase, game::ThreadInitialized) &&
        Read<DWORD>(imageBase, game::GameThreadId) == GetCurrentThreadId();
}

// Emit one bounded diagnostic line without blocking gameplay when the log cannot be opened.
void Log(const char* format, ...) noexcept {
    char line[768]{};
    va_list args;
    va_start(args, format);
    const int length = std::vsnprintf(line, sizeof(line) - 2, format, args);
    va_end(args);
    if (length < 0 || static_cast<size_t>(length) >= sizeof(line) - 2) return;
    line[length] = '\r';
    line[length + 1] = '\n';
    AcquireSRWLockExclusive(&logLock);
    if (logFile != INVALID_HANDLE_VALUE) {
        DWORD written{};
        WriteFile(logFile, line, static_cast<DWORD>(length + 2), &written, nullptr);
    }
    ReleaseSRWLockExclusive(&logLock);
    OutputDebugStringA(line);
}
} // namespace nws

// Remember the module handle for the loader's diagnostic and retirement callbacks.
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) nws::module = instance;
    return TRUE;
}

// Set up a diagnostic session when UE4SS Lite starts the mod.
extern "C" __declspec(dllexport) void* ue4ssl_mod_start_v1(const void*) noexcept {
    nws::OpenLog();
    return &nws::module;
}

// Validate and install after Unreal becomes available.
extern "C" __declspec(dllexport) void ue4ssl_mod_on_unreal_init_v1(void* instance) noexcept {
    if (instance == &nws::module) nws::Install();
}

// Remove the detours before closing the log. In-flight trampolines stay pinned.
extern "C" __declspec(dllexport) void ue4ssl_mod_uninstall_v1(void* instance) noexcept {
    if (instance != &nws::module) return;
    if (nws::enabled.exchange(false, std::memory_order_acq_rel)) MH_DisableHook(MH_ALL_HOOKS);
    AcquireSRWLockExclusive(&nws::logLock);
    if (nws::logFile != INVALID_HANDLE_VALUE) CloseHandle(nws::logFile);
    nws::logFile = INVALID_HANDLE_VALUE;
    ReleaseSRWLockExclusive(&nws::logLock);
}
