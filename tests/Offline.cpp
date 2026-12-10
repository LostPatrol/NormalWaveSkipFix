// Focused component checks for natural retry boundaries, center recovery and queue attribution.
#include <cstdio>
#include <cstdlib>
#include "Runtime.h"

namespace {
using namespace nws;

// Mock graph coordinates give the two shield-side references different components.
constexpr Vec Inside{120.0f, 0.0f, 0.0f}, Outside{-220.0f, 0.0f, 0.0f};
// A stock success can be toggled separately from alternate placement and route checks.
bool stockPoint{}, insidePoint{}, shortOutside{}, blockedExit{}, projectStock{}, projectDirect{};
int centerCalls{}, connectionCalls{};
Vec directPoint{};
float stockProjectionRadius = StockProjectionPadding;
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

// The isolated surface is visible only to probes that come within projection range.
bool Project(void*, uint8_t, uint8_t, const Vec* origin, float radius, Vec* out) {
    if (projectStock && radius == stockProjectionRadius) {
        *out = *origin;
        return true;
    }
    if (!projectDirect || DistanceSquared(*origin, directPoint) > radius * radius) return false;
    *out = directPoint;
    return true;
}

// The toy navigation graph uses X sign for its two disconnected regions.
bool Connected(void*, uint8_t, uint8_t, const Vec* a, const Vec* b) {
    ++connectionCalls;
    return (a->x < 0) == (b->x < 0) && !(blockedExit && b->x == Outside.x);
}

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
    projectStock = stockPoint = true;
    Check(RecoverProjection(work, nullptr, &original, StockProjectionPadding, &out) &&
        RecoverConnection(work, nullptr, &original, &out) && work.stockConnection,
        "stock origin and stock connection take precedence");
    Check(RecoverCenter(work, nullptr, &original, BaseSearch, &out) && out.x == 2900 && centerCalls == 1,
        "stock center passed through once");

    work = {};
    work.scannedAnchors = true;
    work.pawnCount = 2;
    work.pawns[0].position = Inside;
    work.pawns[1].position = Outside;
    Check(RecoverConnection(work, nullptr, &Inside, &Outside) && !work.stockConnection &&
        RecoverCenter(work, nullptr, &Outside, BaseSearch, &out) && work.source == Source::Player && out.x == -3000,
        "single disconnected reference can use an alternate dwarf");
    work.pawnCount = 1;
    Check(!RecoverCenter(work, nullptr, &Outside, BaseSearch, &out) && !work.directSearched,
        "ordinary disconnected centers remain pending");

    work = {};
    work.scannedAnchors = true;
    work.pawnCount = work.shieldCount = 1;
    work.anchorCount = 2;
    work.anchors[0] = {Inside, Source::ShieldInside};
    work.anchors[1] = {Outside, Source::ShieldOutside};
    projectStock = stockPoint = false;
    work.lastAttempt = true;
    centerCalls = 0;
    Check(RecoverProjection(work, nullptr, &original, PlayerProjection, &out) && out.x == Inside.x,
        "failed stock projection selects the player-side shield anchor");
    Check(RecoverConnection(work, nullptr, &original, &Inside), "shield anchors reach center qualification");
    Check(RecoverCenter(work, nullptr, &Inside, BaseSearch, &out) &&
        work.source == Source::ShieldOutside && out.x == -3000 && centerCalls == 2 && !work.directSearched,
        "verified shield exit takes priority even on the last attempt");
    work.lastAttempt = false;
    insidePoint = true;
    Check(RecoverCenter(work, nullptr, &Inside, BaseSearch, &out) && work.source == Source::ShieldInside && out.x == 3000,
        "legal player-side center has priority");
    insidePoint = false;
    blockedExit = true;
    Check(!RecoverCenter(work, nullptr, &Inside, BaseSearch, &out), "a shield center must reach its verified exit");
    blockedExit = false;
    shortOutside = true;
    Check(!RecoverCenter(work, nullptr, &Inside, BaseSearch, &out), "outside placement too close is rejected");
    shortOutside = false;
}

// Require the final attempt, the raw stock midpoint and the derived R plus 30 m boundary.
void TestDirectCenter() {
    constexpr Vec midpoint{8000.0f, 1200.0f, -2400.0f};
    constexpr float spread = 800.0f;
    const Attempt initial = [&] {
        Attempt work;
        work.scannedAnchors = true;
        work.pawnCount = 2;
        work.pawns[0].position = {midpoint.x - 700.0f, midpoint.y, midpoint.z};
        work.pawns[1].position = {midpoint.x + 700.0f, midpoint.y, midpoint.z};
        return work;
    }();
    const float projectionRadius = spread + StockProjectionPadding;
    Vec out{};
    projectDirect = true;
    directPoint = {midpoint.x + 3600.0f, midpoint.y, midpoint.z};

    Attempt work = initial;
    work.lastAttempt = true;
    Check(!RecoverCenter(work, nullptr, &midpoint, spread + BaseSearch, &out) && !work.directSearched,
        "a final attempt requires a captured stock projection origin");

    work = initial;
    Check(!RecoverProjection(work, nullptr, &midpoint, projectionRadius, &out) && !work.directSearched,
        "no-P failures wait until the last attempt");

    work = initial;
    work.lastAttempt = true;
    centerCalls = connectionCalls = 0;
    Check(RecoverProjection(work, nullptr, &midpoint, projectionRadius, &out) &&
        work.directReady && work.searchRadius == spread + BaseSearch && out.x == directPoint.x,
        "the final no-P attempt searches from the stock midpoint at R plus 30 m");
    Check(RecoverConnection(work, nullptr, &work.pawns[0].position, &out) &&
        RecoverCenter(work, nullptr, &out, work.searchRadius, &out) &&
        work.source == Source::Direct && out.x == directPoint.x && centerCalls == 0 && connectionCalls == 0,
        "dispatch reuses the same direct center without an extra search or reachability call");

    work = initial;
    work.lastAttempt = true;
    stockProjectionRadius = projectionRadius;
    projectStock = true;
    Check(RecoverProjection(work, nullptr, &midpoint, projectionRadius, &out) && !work.directSearched &&
        RecoverConnection(work, nullptr, &work.pawns[0].position, &out) &&
        RecoverCenter(work, nullptr, &out, spread + BaseSearch, &out) && work.source == Source::Direct,
        "a valid P can still use the final fallback after ordinary center selection fails");
    projectStock = false;
    stockProjectionRadius = StockProjectionPadding;

    work = initial;
    work.lastAttempt = true;
    directPoint.x = midpoint.x + spread + BaseSearch + 20.0f;
    Check(!RecoverProjection(work, nullptr, &midpoint, projectionRadius, &out) && work.directSearched && !work.directReady,
        "a projected point outside the R plus 30 m sphere remains ineligible");
    projectDirect = false;
}

// Check that pauses preserve the retry budget and both limits eventually retire it.
void TestRetry() {
    RetryWindow retry{1, 400, 150, 1, 0.0f};
    retry.Advance(100.0f, true);
    Check(retry.activeTime == 0.0f && retry.CanRetry() && !retry.IsFinalAttempt(),
        "paused recovery retains its time budget");
    retry.Advance(RetryLimit - 1.0f, false);
    Check(retry.CanRetry(), "recovery remains eligible inside its time budget");
    retry.Advance(1.0f, false);
    Check(!retry.CanRetry() && retry.IsFinalAttempt() && retry.DueAtDeadline(false) && !retry.DueAtDeadline(true),
        "time budget makes the final attempt due on the unpaused tick");
    retry.activeTime = 0.0f;
    retry.attempts = MaxAttempts - 1;
    Check(retry.IsFinalAttempt() && !retry.DueAtDeadline(false), "attempt cap marks the last scheduled attempt");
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
    TestDirectCenter();
    TestRetry();
    TestQueue();
    TestChatNotice();
    TestGateways();
    std::puts("offline recovery, retry, queue, chat and factory gateway checks passed");
}
