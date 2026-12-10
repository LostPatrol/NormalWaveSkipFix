// Validate the stock executable without executing it or writing to its mapping.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <MinHook.h>
#include <cstdio>

#include "Bindings.h"

namespace {
namespace g = nws::game;

// All 13 production detours must be constructible from the reviewed machine code.
constexpr uint32_t Targets[] = {
    g::WaveTick, g::WeightedChoice, g::PlayerAlive, g::Project, g::Connected, g::Center,
    g::MatchEnded, g::ShieldActivate, g::RefineSpawn, g::QueueConstructor, g::QueueTick,
    g::FactoryPrepare, g::FactorySucceeded
};
// Give the trampoline builder enough original bytes to examine instructions and padding.
constexpr size_t Prefix = 16, EntrySpan = 96;

// A dummy destination is used only for construction in the scratch image.
void Replacement() noexcept {}

// Confirm MinHook can relocate each entry and restore its original bytes.
bool VerifyTrampolines(const g::pe::Image& image) noexcept {
    auto* scratch = static_cast<unsigned char*>(VirtualAlloc(nullptr, image.size,
        MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!scratch) return false;
    bool ok = MH_Initialize() == MH_OK;
    for (const uint32_t rva : Targets) {
        if (!ok) break;
        std::memcpy(scratch + rva - Prefix, image.base + rva - Prefix, EntrySpan);
        void* trampoline{};
        const auto result = MH_CreateHook(scratch + rva, reinterpret_cast<void*>(&Replacement), &trampoline);
        if (result != MH_OK || !trampoline) {
            std::fprintf(stderr, "trampoline_failed rva=%08x status=%d\n", rva, static_cast<int>(result));
            ok = false;
        }
    }
    if (ok && MH_EnableHook(MH_ALL_HOOKS) != MH_OK) ok = false;
    if (ok && MH_DisableHook(MH_ALL_HOOKS) != MH_OK) ok = false;
    for (const uint32_t rva : Targets) {
        if (ok && std::memcmp(scratch + rva - Prefix, image.base + rva - Prefix, EntrySpan)) ok = false;
    }
    MH_Uninitialize();
    VirtualFree(scratch, 0, MEM_RELEASE);
    return ok;
}
} // namespace

// Map the requested PE read-only and check the same profile used at loader startup.
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        std::fputs("Usage: verify-bindings.exe <FSD-Win64-Shipping.exe>\n", stderr);
        return 2;
    }
    HANDLE file = CreateFileW(argv[1], GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return 2;
    HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    CloseHandle(file);
    if (!mapping) return 2;
    const auto* view = static_cast<const unsigned char*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0));
    CloseHandle(mapping);
    if (!view) return 2;

    MEMORY_BASIC_INFORMATION firstPage{};
    g::pe::Image headers, image;
    headers.base = view;
    if (VirtualQuery(view, &firstPage, sizeof(firstPage))) headers.size = firstPage.RegionSize;
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    const char* failed = "invalid_pe";
    if (g::pe::read(headers, 0, dos) && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew >= 0 &&
        g::pe::read(headers, static_cast<size_t>(dos.e_lfanew), nt) &&
        g::pe::openImage(view, nt.OptionalHeader.SizeOfImage, image)) {
        failed = g::Validate(image, static_cast<uintptr_t>(nt.OptionalHeader.ImageBase));
        if (failed && !g::Validate(image, reinterpret_cast<uintptr_t>(view))) failed = nullptr;
        if (!failed && !g::ValidateChat(image, static_cast<uintptr_t>(nt.OptionalHeader.ImageBase)) &&
            !g::ValidateChat(image, reinterpret_cast<uintptr_t>(view))) failed = "chat_contract";
        if (!failed && !VerifyTrampolines(image)) failed = "scratch_trampolines";
    }
    UnmapViewOfFile(view);
    if (failed) {
        std::fprintf(stderr, "binding_skipped %s\n", failed);
        return 1;
    }
    std::printf("binding_compatible build=%u native_entries=pass call_relationships=pass chat_contract=pass scratch_trampolines=%zu\n",
        g::Build, std::size(Targets));
    return 0;
}
