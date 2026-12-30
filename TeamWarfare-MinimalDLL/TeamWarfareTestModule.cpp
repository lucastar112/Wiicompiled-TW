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
        host->log == nullptr) {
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
