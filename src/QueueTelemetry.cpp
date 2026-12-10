// Attribute genuine normal-wave queue appends and observe factory results in stock order.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <intrin.h>

#include "Runtime.h"

extern "C" {
uintptr_t NwfPrepareReturn{}, NwfSuccessReturn{};
void* NwfPrepareTrampoline{};
void* NwfSuccessTrampoline{};
}

namespace nws {
ConstructorFn stockConstructor{};
ComponentTick stockQueueTick{};

namespace {
// A rolling per-wave log tolerates temporary cap waits without holding game objects.
constexpr size_t SummaryLimit = 64;
struct Summary {
    uint64_t wave{};
    int32_t queued{}, created{}, failed{}, prevCreated{}, prevFailed{}, prevRemaining{-1}, prevCapacity{-1};
    int32_t remaining{}, atCapacity{};
    ChatNotice notice{};
};

// Slot attribution follows one active mission's stock spawn manager.
void* queueOwner{};
void* queueWorld{};
QueueLedger ledger;
std::array<Summary, SummaryLimit> summaries{};
thread_local void* queueTickOwner{};

// Validate an array snapshot before deriving an index from a native queue slot.
bool View(const void* owner, Array<unsigned char>& array) noexcept {
    array = Read<Array<unsigned char>>(owner, game::Queue);
    return array.count >= 0 && array.count <= array.max && (!array.count || array.data);
}

// Convert a stock slot address to an index after validating the live array.
int32_t IndexOf(const Array<unsigned char>& array, const void* slot) noexcept {
    const auto first = reinterpret_cast<uintptr_t>(array.data), item = reinterpret_cast<uintptr_t>(slot);
    if (!array.data || item < first || (item - first) % game::SlotSize) return -1;
    const auto index = (item - first) / game::SlotSize;
    return index < static_cast<uintptr_t>(array.count) ? static_cast<int32_t>(index) : -1;
}

// Look up the diagnostic counters for an attributed request.
Summary& Group(uint64_t id) noexcept { return summaries[id % summaries.size()]; }

// Forget uncertain attribution and allow the next wave to establish a fresh baseline.
void DropTrace(const char* reason) noexcept {
    if (queueOwner) Log("queue_tracking_reset reason=%s", reason);
    queueOwner = queueWorld = nullptr;
    summaries = {};
}

// Reconcile a removal only after the stock queue has committed it.
bool Settle(int32_t count, bool finished = false) noexcept {
    const auto outcome = ledger.Reconcile(count, finished);
    if (outcome.result == QueueLedger::Result::Lost) {
        DropTrace("queue_shape_changed");
        return false;
    }
    if (outcome.wave) {
        auto& group = Group(outcome.wave);
        if (group.wave == outcome.wave) {
            if (outcome.result == QueueLedger::Result::Created) ++group.created;
            if (outcome.result == QueueLedger::Result::FactoryFailed) ++group.failed;
        }
    }
    return true;
}

// Identify capacity pressure on a due request using the same category counters as the queue.
bool AtCapacity(void* owner, const unsigned char* slot) noexcept {
    if (Read<float>(slot, game::Delay) > 0.0f) return false;
    const auto* descriptor = Read<void*>(slot, game::Descriptor);
    if (!descriptor) return false;
    const auto category = Read<uint8_t>(descriptor, game::SpawnCategory);
    return category < std::size(game::ActiveCounts) && game::ActiveCounts[category] &&
        Read<int32_t>(owner, game::ActiveCounts[category]) >= Read<int32_t>(owner, game::CapacityLimits[category]);
}

// Report changes and completion. Capacity is a snapshot, separate from observed factory failure.
void ReportQueue(void* owner, const Array<unsigned char>& array) noexcept {
    for (auto& group : summaries) group.remaining = group.atCapacity = 0;
    for (int32_t i = 0; i < array.count; ++i) {
        const uint64_t wave = ledger.WaveAt(i);
        if (!wave) continue;
        auto& group = Group(wave);
        if (group.wave != wave) continue;
        ++group.remaining;
        if (AtCapacity(owner, array.data + static_cast<size_t>(i) * game::SlotSize)) ++group.atCapacity;
    }
    for (auto& group : summaries) {
        if (!group.wave) continue;
        if (group.prevRemaining != group.remaining || group.prevCapacity != group.atCapacity ||
            group.prevCreated != group.created || group.prevFailed != group.failed) {
            Log("wave=%llu queue enqueued=%d pending=%d at_capacity=%d created=%d factory_failed=%d",
                static_cast<unsigned long long>(group.wave), group.queued, group.remaining, group.atCapacity,
                group.created, group.failed);
            group.prevRemaining = group.remaining;
            group.prevCapacity = group.atCapacity;
            group.prevCreated = group.created;
            group.prevFailed = group.failed;
        }
        const auto result = group.notice.Take(group.created, group.remaining);
        if (!group.remaining) group = {};
        if (result.repair) PostChat(queueWorld, result);
    }
}
} // namespace

// Attach the result line only to a real, attributed recovery submission.
bool ArmWaveNotice(uint64_t wave, const wchar_t* repair) noexcept {
    auto& group = Group(wave);
    if (group.wave != wave) return false;
    group.notice.repair = repair;
    return true;
}

// Recognize only the reviewed stock chain, allowing transparent DLL frames between it.
bool NormalTrace(uint32_t leafReturn) noexcept {
    void* stack[32]{};
    const auto count = CaptureStackBackTrace(0, static_cast<DWORD>(std::size(stack)), stack, nullptr);
    size_t matched = 0;
    const bool construction = leafReturn == game::ConstructReturn;
    const size_t prefix = construction ? 2 : 1;
    const auto base = reinterpret_cast<uintptr_t>(imageBase);
    for (USHORT i = 0; i < count; ++i) {
        const auto frame = reinterpret_cast<uintptr_t>(stack[i]);
        if (frame < base || frame - base >= imageSize) continue;
        const auto rva = frame - base;
        if (matched == 0) {
            if (rva != leafReturn) return false;
        } else if (matched < prefix) {
            if (rva != game::EnqueueReturns[0] && rva != game::EnqueueReturns[1]) return false;
        } else if (rva != game::NormalParents[matched - prefix]) {
            return false;
        }
        if (++matched == prefix + std::size(game::NormalParents)) return true;
    }
    return false;
}

// Assign an ID to the stock tail slot once its constructor has accepted the entry.
void* ObserveConstructor(void* slot, const void* source) noexcept {
    const auto* caller = _ReturnAddress();
    void* result = stockConstructor(slot, source);
    if (!From(caller, game::ConstructReturn) || !OnGameThread()) return result;
    auto* attempt = currentAttempt;
    const bool natural = attempt && attempt->chosen && NormalTrace(game::ConstructReturn);
    auto* owner = natural ? Read<void*>(attempt->manager, game::SpawnManager) : queueOwner;
    if (!owner) return result;
    void* world = Read<void*>(owner, game::World);
    if (natural) ++attempt->queued;
    if (!world || (natural && world != attempt->world) || (!natural && world != queueWorld)) return result;
    Array<unsigned char> array{};
    if (!View(owner, array)) return result;
    const int32_t index = IndexOf(array, slot);
    if (index < 0 || index != array.count - 1) return result;
    if (queueOwner == owner && queueWorld == world) Settle(array.count - 1);
    if (queueOwner != owner || queueWorld != world) {
        if (!natural || !ledger.Attach(array.count - 1)) return result;
        if (queueOwner) DropTrace("new_spawn_manager");
        queueOwner = owner;
        queueWorld = world;
    }
    const uint64_t wave = natural ? attempt->wave : 0;
    if (!ledger.Append(index, array.count, wave)) {
        DropTrace("append_mismatch");
        return result;
    }
    if (wave) {
        auto& group = Group(wave);
        if (group.wave != wave) {
            group = {};
            group.wave = wave;
        }
        ++group.queued;
    }
    return result;
}

// Run the original queue tick and settle the last observed factory outcome.
void ObserveQueueTick(void* owner, float delta, int32_t tick, void* tickFunction) noexcept {
    if (!OnGameThread() || !queueOwner || queueOwner != owner || queueTickOwner ||
        Read<void*>(owner, game::World) != queueWorld) {
        stockQueueTick(owner, delta, tick, tickFunction);
        return;
    }
    Array<unsigned char> before{};
    if (View(owner, before) && Settle(before.count)) queueTickOwner = owner;
    else DropTrace("tick_start_mismatch");
    stockQueueTick(owner, delta, tick, tickFunction);
    queueTickOwner = nullptr;
    Array<unsigned char> after{};
    if (queueOwner == owner && View(owner, after) && Settle(after.count, true)) ReportQueue(owner, after);
}

// Clear only the retiring World's diagnostics.
void ClearQueue(void* world) noexcept {
    if (queueOwner && queueWorld == world) DropTrace("mission_ended");
}

// Record exactly one stock factory attempt by its live queue index.
void RecordPrepare(void* owner, const void* slot) noexcept {
    if (queueTickOwner != owner || queueOwner != owner) return;
    Array<unsigned char> array{};
    if (!View(owner, array) || !Settle(array.count) || !ledger.Attempt(IndexOf(array, slot)))
        DropTrace("factory_prepare_mismatch");
}

// Match the post-factory success branch against the same live queue index.
void RecordSuccess(void* owner, const void* slot) noexcept {
    if (queueTickOwner != owner || queueOwner != owner) return;
    Array<unsigned char> array{};
    if (!View(owner, array) || !ledger.MarkCreated(IndexOf(array, slot))) DropTrace("factory_success_mismatch");
}
} // namespace nws

// These callbacks are reached only from the audited return addresses in the gateways.
extern "C" void NwfOnPrepare(void* owner, const void* slot) noexcept {
    if (nws::OnGameThread()) nws::RecordPrepare(owner, slot);
}

// Capture the successful factory outcome before the stock actor is registered.
extern "C" void NwfOnSuccess(void* owner, const void* slot) noexcept {
    if (nws::OnGameThread()) nws::RecordSuccess(owner, slot);
}
