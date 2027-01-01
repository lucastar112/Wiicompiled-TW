#include "team_warfare_module.h"

#include <cstdint>
#include <cstdio>

namespace {
    TeamWarfareModule::HostApi g_host{};
    bool g_initialized = false;

    void Log(std::uint32_t severity, const char* message) noexcept {
        if (g_initialized && g_host.log != nullptr) {
            g_host.log(severity, message);
        }
    }

    constexpr std::uint32_t kRepeatedTaskCount = 8;

    struct ScheduledTaskData {
        std::uint32_t sequence;
    };

    ScheduledTaskData g_taskData[kRepeatedTaskCount]{};
    std::uint32_t g_executedTaskCount = 0;
    bool g_taskOrderValid = true;

    void ScheduledSmokeTest(void* userData) noexcept {
        const auto* task = static_cast<const ScheduledTaskData*>(userData);

        if (task == nullptr) {
            g_taskOrderValid = false;
            Log(2, "Scheduled task received null userData.");
            return;
        }

        if (task->sequence != g_executedTaskCount) {
            g_taskOrderValid = false;
            Log(2, "Scheduled tasks executed out of FIFO order.");
        }

        ++g_executedTaskCount;

        char message[96]{};
        std::snprintf(
            message,
            sizeof(message),
            "Repeated scheduled task %u executed.",
            task->sequence
        );

        Log(1, message);

        if (g_executedTaskCount == kRepeatedTaskCount) {
            Log(
                g_taskOrderValid ? 1 : 2,
                g_taskOrderValid
                    ? "All 8 scheduled tasks executed in FIFO order."
                    : "Repeated task execution order validation failed."
            );
        }
    }
}

extern "C" __declspec(dllexport)
std::int32_t TW_Initialize(const TeamWarfareModule::HostApi* host) noexcept {
    // Reject incompatible or incomplete host contracts before retaining callbacks.
    if (host == nullptr) {
    return 1;
    }

    if (host->structSize < sizeof(TeamWarfareModule::HostApi)) {
        return 2;
    }

    if (host->abiVersion != TeamWarfareModule::kAbiVersion) {
        return 3;
    }

    if (host->platform != TeamWarfareModule::Platform::WindowsX64) {
        return 4;
    }

    if (host->log == nullptr) {
        return 5;
    }

    if (host->guestMemory.structSize <
        sizeof(TeamWarfareModule::GuestMemoryApi)) {
        return 6;
    }

    if (host->guestMemory.read8 == nullptr ||
        host->guestMemory.read16 == nullptr ||
        host->guestMemory.read32 == nullptr ||
        host->guestMemory.read64 == nullptr) {
        return 7;
    }

    if (host->taskScheduling.structSize <
        sizeof(TeamWarfareModule::TaskSchedulingApi)) {
        return 8;
    }

    if (host->taskScheduling.schedule == nullptr) {
        return 9;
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

    

    g_executedTaskCount = 0;
    g_taskOrderValid = true;
    
    std::uint32_t acceptedTaskCount = 0;
    
    for (std::uint32_t i = 0; i < kRepeatedTaskCount; ++i) {
        g_taskData[i].sequence = i;
    
        std::uint64_t taskId = 0;
    
        const auto result =
            static_cast<TeamWarfareModule::TaskSubmitStatus>(
                g_host.taskScheduling.schedule(
                    g_host.taskScheduling.context,
                    &ScheduledSmokeTest,
                    &g_taskData[i],
                    &taskId
                )
            );
        
        if (result == TeamWarfareModule::TaskSubmitStatus::Accepted &&
            taskId != 0) {
            ++acceptedTaskCount;
        } else {
            Log(2, "Repeated task submission failed.");
        }
    }

char message[96]{};
std::snprintf(
    message,
    sizeof(message),
    "Accepted %u of %u repeated tasks.",
    acceptedTaskCount,
    kRepeatedTaskCount
);

Log(acceptedTaskCount == kRepeatedTaskCount ? 1 : 2, message);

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
