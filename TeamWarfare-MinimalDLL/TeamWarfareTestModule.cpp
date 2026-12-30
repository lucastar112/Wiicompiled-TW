#include "team_warfare_module.h"

#include <cstdint>

namespace {
TeamWarfareModule::HostApi g_host{};
bool g_initialized = false;

void Log(std::uint32_t severity, const char* message) noexcept {
    if (g_initialized && g_host.log != nullptr) {
        g_host.log(severity, message);
    }
}
}

extern "C" __declspec(dllexport)
std::int32_t TW_Initialize(const TeamWarfareModule::HostApi* host) noexcept {
    // Reject incompatible or incomplete host contracts before retaining callbacks.
    if (host == nullptr ||
        host->structSize < sizeof(TeamWarfareModule::HostApi) ||
        host->abiVersion != TeamWarfareModule::kAbiVersion ||
        host->platform != TeamWarfareModule::Platform::WindowsX64 ||
        host->log == nullptr ||
        host->guestMemory.structSize < sizeof(TeamWarfareModule::GuestMemoryApi) ||
        host->guestMemory.read8 == nullptr || host->guestMemory.read16 == nullptr ||
        host->guestMemory.read32 == nullptr || host->guestMemory.read64 == nullptr) {
        return 1;
    }

    // The host currently passes a stack-local HostApi structure. Copy it;
    // retaining the pointer itself would become a dangling reference.
    g_host = *host;
    g_initialized = true;

    Log(1, "Minimal Team Warfare test DLL initialized.");
    Log(1, host->runtimeVersion != nullptr
        ? "Host runtime version string is available."
        : "Host runtime version string is unavailable.");

    // Smoke-test a known mapped address and a deliberately unmapped address.
    // The test never dereferences guest memory directly.
    std::uint8_t value8 = 0;
    std::uint16_t value16 = 0;
    std::uint32_t value32 = 0;
    std::uint64_t value64 = 0;
    const bool read8 = g_host.guestMemory.read8(g_host.guestMemory.context, 0x80000000u, &value8) != 0;
    const bool read16 = g_host.guestMemory.read16(g_host.guestMemory.context, 0x80000000u, &value16) != 0;
    const bool read32 = g_host.guestMemory.read32(g_host.guestMemory.context, 0x80000000u, &value32) != 0;
    const bool read64 = g_host.guestMemory.read64(g_host.guestMemory.context, 0x80000000u, &value64) != 0;
    if (read8 && read16 && read32 && read64) {
        Log(1, "Guest-memory read8/read16/read32/read64 at 0x80000000 succeeded.");
    } else {
        Log(2, "One or more guest-memory scalar reads at 0x80000000 were unavailable.");
    }

    std::uint32_t invalidValue = 0xFFFFFFFFu;
    if (!g_host.guestMemory.read32(g_host.guestMemory.context, 0x08000000u, &invalidValue)) {
        Log(1, "Unmapped guest-memory read at 0x08000000 was rejected safely.");
    } else {
        Log(2, "Address 0x08000000 is mapped in this runtime configuration.");
    }

    return 0;
}

extern "C" __declspec(dllexport)
void TW_Shutdown() noexcept {
    if (!g_initialized) {
        return;
    }

    Log(1, "Minimal Team Warfare test DLL shutting down.");
    g_initialized = false;
    g_host = {};
}
