// Append a local game message through the same subsystem used by the stock chat HUD.
#include "Runtime.h"

namespace nws {
namespace {
using ChatClass = void* (*)();
using GetSubsystem = void* (*)(void*, void*);
using AppendMessage = void (*)(void*, const void*);

// FSDChatMessage copies these FString arrays before broadcasting OnNewMessage.
struct Message {
    double time{};
    uint64_t type{game::GameChatType};
    Array<wchar_t> sender{};
    uint64_t senderType{};
    Array<wchar_t> text{};
    unsigned char emptyNetId[0x28]{};
};
static_assert(sizeof(Message) == 0x60 && offsetof(Message, text) == 0x28);

// Chat binding failure leaves recovery and the file diagnostics usable.
bool available{};
} // namespace

// Enable the optional presentation only after its native contract has been verified.
void InitChat(const game::pe::Image& image, uintptr_t base) noexcept {
    available = game::ValidateChat(image, base);
    if (!available) Log("chat_binding_skipped");
}

// Emit a system line to the current host or solo instance without a chat RPC.
void PostChat(void* world, ChatResult result) noexcept {
    if (!available || !world || !result.repair || !OnGameThread()) return;
    wchar_t text[128]{};
    const int length = FormatChat(text, std::size(text), result);
    if (length <= 0 || static_cast<size_t>(length) >= std::size(text)) return;
    auto* cls = Native<ChatClass>(game::MessagingClass)();
    auto* subsystem = cls ? Native<GetSubsystem>(game::GameInstanceSubsystem)(world, cls) : nullptr;
    if (!subsystem) {
        Log("chat_subsystem_unavailable");
        return;
    }
    Message message;
    message.text = {text, length + 1, length + 1};
    Native<AppendMessage>(game::AppendChat)(subsystem, &message);
}
} // namespace nws
