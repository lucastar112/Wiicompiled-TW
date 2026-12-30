#pragma once

#include <cstdint>
#include <filesystem>
#include <iterator>
#include <stdexcept>
#include <string>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

// Stable native-module ABI boundary. ABI structs use fixed-width scalar types and
// function pointers only; no WiiCompiled implementation types cross the DLL boundary.
namespace TeamWarfareModule {

inline constexpr std::uint32_t kAbiVersion = 2;
inline constexpr wchar_t kRelativeModulePath[] = L"mods\\team-warfare\\TeamWarfare.dll";

enum class Platform : std::uint32_t { WindowsX64 = 1 };
using LogFunction = void (*)(std::uint32_t severity, const char* message);

// Read callbacks return 1 on success and 0 when the guest range is unmapped.
// Values are decoded by WiiCompiled and returned in host integer representation.
using Read8Function = std::int32_t (*)(void* context, std::uint32_t address, std::uint8_t* value);
using Read16Function = std::int32_t (*)(void* context, std::uint32_t address, std::uint16_t* value);
using Read32Function = std::int32_t (*)(void* context, std::uint32_t address, std::uint32_t* value);
using Read64Function = std::int32_t (*)(void* context, std::uint32_t address, std::uint64_t* value);

struct GuestMemoryApi {
    std::uint32_t structSize;
    void* context;
    Read8Function read8;
    Read16Function read16;
    Read32Function read32;
    Read64Function read64;
};

struct HostApi {
    std::uint32_t structSize;
    std::uint32_t abiVersion;
    Platform platform;
    std::uint32_t reserved;
    const char* runtimeVersion;
    LogFunction log;
    GuestMemoryApi guestMemory;
};

using InitializeFunction = std::int32_t (*)(const HostApi* host);
using ShutdownFunction = void (*)();
GuestMemoryApi MakeGuestMemoryApi() noexcept;

class Module final {
public:
    Module() = default;
    ~Module() { Unload(); }
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    void Load(const char* runtimeVersion, LogFunction log) {
#if defined(_WIN32)
        if (handle_ != nullptr) throw std::logic_error("Team Warfare module is already loaded.");
        wchar_t executablePath[32768]{};
        const DWORD length = GetModuleFileNameW(nullptr, executablePath,
                                                 static_cast<DWORD>(std::size(executablePath)));
        if (length == 0 || length >= std::size(executablePath))
            throw std::runtime_error("Could not determine the WiiCompiled executable directory.");

        const std::filesystem::path modulePath =
            std::filesystem::path(executablePath).parent_path() / kRelativeModulePath;
        handle_ = LoadLibraryW(modulePath.c_str());
        if (handle_ == nullptr)
            throw std::runtime_error("Team Warfare profile selected, but TeamWarfare.dll could not be loaded from " +
                                     modulePath.string() + " (Windows error " +
                                     std::to_string(GetLastError()) + ").");

        const auto initialize = reinterpret_cast<InitializeFunction>(GetProcAddress(handle_, "TW_Initialize"));
        shutdown_ = reinterpret_cast<ShutdownFunction>(GetProcAddress(handle_, "TW_Shutdown"));
        if (initialize == nullptr || shutdown_ == nullptr) {
            UnloadLibraryOnly();
            throw std::runtime_error("TeamWarfare.dll must export TW_Initialize and TW_Shutdown (ABI v2).");
        }

        const GuestMemoryApi memory = MakeGuestMemoryApi();
        const HostApi host{sizeof(HostApi), kAbiVersion, Platform::WindowsX64, 0, runtimeVersion, log, memory};
        if (initialize(&host) != 0) {
            UnloadLibraryOnly();
            throw std::runtime_error("TeamWarfare.dll rejected initialization (TW_Initialize returned failure).");
        }
        initialized_ = true;
#else
        (void)runtimeVersion;
        (void)log;
        throw std::runtime_error("The Team Warfare native DLL profile is currently supported only by Windows x64.");
#endif
    }

    void Unload() noexcept {
#if defined(_WIN32)
        if (handle_ == nullptr) return;
        if (initialized_ && shutdown_ != nullptr) {
            try { shutdown_(); } catch (...) { /* Never allow exceptions across the C ABI. */ }
        }
        initialized_ = false;
        shutdown_ = nullptr;
        FreeLibrary(handle_);
        handle_ = nullptr;
#endif
    }

private:
#if defined(_WIN32)
    void UnloadLibraryOnly() noexcept {
        if (handle_ != nullptr) FreeLibrary(handle_);
        handle_ = nullptr;
        shutdown_ = nullptr;
        initialized_ = false;
    }
    HMODULE handle_ = nullptr;
    ShutdownFunction shutdown_ = nullptr;
    bool initialized_ = false;
#endif
};

} // namespace TeamWarfareModule
