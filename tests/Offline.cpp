// Focused component checks for natural retry boundaries, center recovery and queue attribution.
#include <cstdio>
#include <cstdlib>
#include "Runtime.h"

namespace {
using namespace nws;

// Mock graph coordinates give the two shield-side references different components.
constexpr Vec Inside{120.0f, 0.0f, 0.0f}, Outside{-220.0f, 0.0f, 0.0f};
// A stock success can be toggled separately from both recovery sides.
bool stockPoint{}, insidePoint{}, shortOutside{};
int centerCalls{};
// Verify the gateways preserve four native arguments while observing their slot context.
int prepareCalls{}, successCalls{};
void* seenOwner{};
const void* seenSlot{};

// Stop with the specific failed behavior rather than relying on release-mode asserts.
void Check(bool ok, const char* expectation) {
    if (ok) return;
    std::fprintf(stderr, "FAIL: %s\n", expectation);
    std::exit(1);
}

// A sealed stock projection returns false and leaves the original destination untouched.
bool Project(void*, uint8_t, uint8_t, const Vec*, float, Vec*) { return false; }

// The toy navigation graph uses X sign for its two disconnected regions.
bool Connected(void*, uint8_t, uint8_t, const Vec* a, const Vec* b) { return (a->x < 0) == (b->x < 0); }

// The stock mock accepts whichever side has a legal center in the current case.
bool Center(void*, uint8_t, uint8_t, const Vec* origin, float, Vec* out) {
    ++centerCalls;
    if (origin->x == Inside.x) {
        *out = {3000.0f, 0.0f, 0.0f};
        return insidePoint;
    }
    if (origin->x == Outside.x) {
        *out = {shortOutside ? -1500.0f : -3000.0f, 0.0f, 0.0f};
        return true;
    }
    *out = {2900.0f, 0.0f, 0.0f};
    return stockPoint;
}

// Check unchanged stock choices, alternate dwarves, both shield sides and actual distance.
void TestCenters() {
    Attempt work;
    constexpr Vec original{};
    Vec out{};
    work.scannedAnchors = true;
    work.pawnCount = 1;
    stockPoint = true;
    Check(RecoverCenter(work, nullptr, &original, BaseSearch, &out) && out.x == 2900 && centerCalls == 1,
        "stock center passed through once");

    work = {};
    work.scannedAnchors = true;
    work.pawnCount = 2;
    work.pawns[1].position = Outside;
    Check(RecoverConnection(work, nullptr, &Inside, &Outside) && work.source == Source::Player && !work.relaxed,
        "single disconnected reference can use an alternate dwarf");

    work = {};
    work.scannedAnchors = true;
    work.pawnCount = work.shieldCount = 1;
    work.anchorCount = 2;
    work.anchors[0] = {Inside, Source::ShieldInside};
    work.anchors[1] = {Outside, Source::ShieldOutside};
    stockPoint = false;
    centerCalls = 0;
    Check(RecoverProjection(work, nullptr, &original, PlayerProjection, &out) && out.x == Inside.x,
        "failed stock projection selects the player-side shield anchor");
    Check(RecoverCenter(work, nullptr, &Inside, BaseSearch, &out) &&
        work.source == Source::ShieldOutside && out.x == -3000 && centerCalls == 2,
        "short interior recovers to the verified outside component");
    insidePoint = true;
    Check(RecoverCenter(work, nullptr, &Inside, BaseSearch, &out) && work.source == Source::ShieldInside && out.x == 3000,
        "legal player-side center has priority");
    insidePoint = false;
    shortOutside = true;
    Check(!RecoverCenter(work, nullptr, &Inside, BaseSearch, &out), "outside placement too close is rejected");
}

// Check that pauses preserve the retry budget and both limits eventually retire it.
void TestRetry() {
    RetryWindow retry{1, 400, 150, 1, 0.0f};
    retry.Advance(100.0f, true);
    Check(retry.activeTime == 0.0f && retry.CanRetry(), "paused recovery retains its time budget");
    retry.Advance(RetryLimit - 1.0f, false);
    Check(retry.CanRetry(), "recovery remains eligible inside its time budget");
    retry.Advance(1.0f, false);
    Check(!retry.CanRetry(), "time budget expires");
    retry.activeTime = 0.0f;
    retry.attempts = MaxAttempts;
    Check(!retry.CanRetry(), "attempt budget expires independently");
}

// Check a waiting slot, nested appends, successful creation, failure and remove-at-swap.
void TestQueue() {
    QueueLedger ledger;
    using Result = QueueLedger::Result;
    Check(ledger.Attach(1) && ledger.Append(1, 2, 100), "attach and append a normal-wave slot");
    Check(ledger.Reconcile(2, true).result == Result::Waiting, "a waiting request remains queued");
    Check(ledger.Attempt(1), "prepare an attributed factory attempt");
    Check(ledger.Reconcile(2).result == Result::Waiting && ledger.Append(2, 3, 101), "append during factory processing");
    Check(ledger.MarkCreated(1), "match the non-null result to its slot");
    auto result = ledger.Reconcile(2);
    Check(result.result == Result::Created && result.wave == 100 && ledger.WaveAt(1) == 101,
        "settle successful removal and carry the swapped tail identity");
    Check(ledger.Attempt(1), "prepare the swapped entry");
    result = ledger.Reconcile(1, true);
    Check(result.result == Result::FactoryFailed && result.wave == 101, "settle the observed null result");
    Check(ledger.Reconcile(0, true).result == Result::Lost, "unobserved removals invalidate telemetry");
}

// Report one final result after actual creation or exhaustion, including exact chat text.
void TestChatNotice() {
    ChatNotice notice{L"shield"};
    Check(!notice.Take(0, 3).repair, "capacity wait does not produce a chat result");
    wchar_t text[128]{};
    Check(FormatChat(text, std::size(text), notice.Take(1, 2)) > 0 &&
        !std::wcscmp(text, L"NormalWaveSkipFix: shield-success"), "first created actor reports success");
    Check(!notice.Take(3, 0).repair, "later creations do not repeat the line");
    notice.repair = L"retry";
    Check(FormatChat(text, std::size(text), notice.Take(0, 0)) > 0 &&
        !std::wcscmp(text, L"NormalWaveSkipFix: retry-fail"), "exhausted attempts report failure");
    Check(!notice.Take(0, 0).repair, "a failure line is consumed once");
}

// Serve as the original factory helper and encode its four arguments in the return value.
uintptr_t GatewayTarget(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) noexcept {
    return a + 2 * b + 3 * c + 4 * d;
}
} // namespace

extern "C" {
uintptr_t NwfPrepareReturn{}, NwfSuccessReturn{};
void* NwfPrepareTrampoline{};
void* NwfSuccessTrampoline{};
uintptr_t TestPrepareCall(void*, const void*, bool);
uintptr_t TestSuccessCall(void*, const void*, bool);

// Check that the bridge receives the native nonvolatile slot registers.
void NwfOnPrepare(void* owner, const void* slot) noexcept {
    ++prepareCalls;
    seenOwner = owner;
    seenSlot = slot;
}

// Verify the after-factory callback carries the same native context.
void NwfOnSuccess(void* owner, const void* slot) noexcept {
    ++successCalls;
    seenOwner = owner;
    seenSlot = slot;
}
}

// Run the real gateway object with both correct and unrelated return sites.
void TestGateways() {
    NwfPrepareTrampoline = NwfSuccessTrampoline = reinterpret_cast<void*>(&GatewayTarget);
    int owner{}, slot{};
    const auto expected = GatewayTarget(11, 22, 33, 44);
    Check(TestPrepareCall(&owner, &slot, true) == expected && prepareCalls == 1 &&
        seenOwner == &owner && seenSlot == &slot, "prepare bridge forwards arguments and observes the exact site");
    Check(TestPrepareCall(&owner, &slot, false) == expected && prepareCalls == 1,
        "prepare bridge passes unrelated callers through");
    Check(TestSuccessCall(&owner, &slot, true) == expected && successCalls == 1 &&
        seenOwner == &owner && seenSlot == &slot, "success bridge forwards arguments and observes the exact site");
    Check(TestSuccessCall(&owner, &slot, false) == expected && successCalls == 1,
        "success bridge passes unrelated callers through");
}

namespace nws {
// Only the three stock queries used by the policy fixture are invoked.
const unsigned char* imageBase{};
ProjectFn stockProject = &Project, stockCenter = &Center;
ConnectedFn stockConnected = &Connected;
AliveFn stockAlive{};
}

// Execute the isolated policy checks without starting the game.
int main() {
    TestCenters();
    TestRetry();
    TestQueue();
    TestChatNotice();
    TestGateways();
    std::puts("offline recovery, retry, queue, chat and factory gateway checks passed");
}
