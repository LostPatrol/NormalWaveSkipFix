// Geometry, bounded retry state and queue accounting shared with offline checks.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace nws {
// Stock normal-wave navigation uses this surface path size and these two modes.
inline constexpr uint8_t PathSize = 2, ProjectionMode = 1, CenterMode = 0;
// Distances are Unreal centimeters. Only a recovered center uses the distance band.
inline constexpr float PlayerProjection = 300.0f, BaseSearch = 3000.0f, DistanceSlack = 500.0f;
// The stock projection receives R plus this padding, while center selection receives R plus BaseSearch.
inline constexpr float StockProjectionPadding = 300.0f;
// Allow per-frame timers to preserve stock pause behavior during the recovery window.
inline constexpr int RetrySeconds = 1, MaxAttempts = 13;
inline constexpr float RetryLimit = 12.0f;

// FVector has three single-precision components in this UE4 game.
struct Vec { float x{}, y{}, z{}; };
static_assert(sizeof(Vec) == 12);

// Test vectors before passing them to native navigation and collision helpers.
inline bool Valid(Vec v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// Use actual pawn coordinates for distances, with or without a recovered reference point.
inline float DistanceSquared(Vec a, Vec b) noexcept {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x*x + y*y + z*z;
}

// Keep recovered centers near the stock distance for a group, including spread-out teams.
inline bool WithinRecoveryDistance(Vec center, float stockRadius, float nearestSquared) noexcept {
    const float maximum = 2.0f * stockRadius - BaseSearch + DistanceSlack;
    const float minimum = BaseSearch - DistanceSlack;
    return Valid(center) && std::isfinite(maximum) && maximum >= minimum &&
        nearestSquared >= minimum * minimum && nearestSquared <= maximum * maximum;
}

// One unresolved native attempt retains its difficulty and first normal interval.
struct RetryWindow {
    uint64_t wave{};
    int32_t difficulty{}, interval{}, attempts{};
    float activeTime{};

    // Advance by the same unpaused time used for the stock natural-wave timer.
    void Advance(float delta, bool paused) noexcept {
        if (wave && !paused && std::isfinite(delta) && delta > 0.0f) activeTime += delta;
    }

    // Both bounds apply, even when a timer or task state is changed by another mod.
    bool CanRetry() const noexcept {
        return attempts < MaxAttempts && activeTime < RetryLimit;
    }

    // The last allowed attempt can use the disconnected search after all other choices fail.
    bool IsFinalAttempt() const noexcept {
        return wave && (attempts >= MaxAttempts - 1 || activeTime >= RetryLimit);
    }

    // Run the final stock attempt on the deadline even if the short timer still has time left.
    bool DueAtDeadline(bool paused) const noexcept {
        return wave && !paused && activeTime >= RetryLimit;
    }
};

// Track stock queue slots in place even when storage reallocates or remove-at-swap moves a slot.
// The observer deliberately drops attribution if the native count changes unexpectedly.
class QueueLedger {
public:
    // A diagnostic limit leaves the game's actual queue and capacity policy unrestricted.
    static constexpr size_t Capacity = 8192;
    enum class Result { Waiting, Created, FactoryFailed, Lost };
    struct Outcome { Result result; uint64_t wave; };

    // Establish a baseline consisting of currently queued, unrelated requests.
    bool Attach(int count) noexcept {
        if (count < 0 || count > static_cast<int>(Capacity)) return false;
        count_ = count;
        slot_ = -1;
        created_ = false;
        for (int i = 0; i < count_; ++i) waves_[i] = 0;
        return true;
    }

    // Match an observed tail append to the current native count.
    bool Append(int index, int count, uint64_t wave) noexcept {
        if (count != count_ + 1 || index != count_ || count > static_cast<int>(Capacity)) return false;
        waves_[count_++] = wave;
        return true;
    }

    // Record the slot at the actual factory call path, after the stock cap gate.
    bool Attempt(int index) noexcept {
        if (slot_ >= 0 || index < 0 || index >= count_) return false;
        slot_ = index;
        created_ = false;
        return true;
    }

    // The stock post-factory success branch is reached only for a non-null Actor.
    bool MarkCreated(int index) noexcept {
        if (index != slot_ || index < 0) return false;
        created_ = true;
        return true;
    }

    // Settle a single completed factory attempt after stock swaps and decrements the array.
    Outcome Reconcile(int count, bool tickFinished = false) noexcept {
        if (count == count_) {
            return {tickFinished && slot_ >= 0 ? Result::Lost : Result::Waiting, 0};
        }
        if (slot_ < 0 || count != count_ - 1) return {Result::Lost, 0};
        const uint64_t wave = waves_[slot_];
        waves_[slot_] = waves_[--count_];
        slot_ = -1;
        return {created_ ? Result::Created : Result::FactoryFailed, wave};
    }

    // Read attribution for the still-queued requests.
    uint64_t WaveAt(int index) const noexcept { return waves_[index]; }

private:
    std::array<uint64_t, Capacity> waves_{};
    int count_{}, slot_{-1};
    bool created_{};
};
} // namespace nws
