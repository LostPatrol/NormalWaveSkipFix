// Format and resolve a single chat notice for a recovered natural wave.
#pragma once

#include <cstddef>
#include <cwchar>
#include <utility>

namespace nws {
struct ChatResult {
    const wchar_t* repair{};
    bool success{};
};

struct ChatNotice {
    const wchar_t* repair{};

    // Wait while a wave has only pending requests. Consume its notice on the first result.
    ChatResult Take(int created, int remaining) noexcept {
        if (created == 0 && remaining > 0) return {};
        return {std::exchange(repair, nullptr), created > 0};
    }
};

// Compose the exact visible text in the stock system-message body.
inline int FormatChat(wchar_t* buffer, size_t size, ChatResult result) noexcept {
    return result.repair ? std::swprintf(buffer, size, L"NormalWaveSkipFix: %ls-%ls",
        result.repair, result.success ? L"success" : L"fail") : -1;
}
} // namespace nws
