# Team Warfare native module ABI v1 (initial lifecycle milestone)

This is the first host-side loading boundary. It intentionally does **not** expose guest RAM,
translated game functions, hooks, render callbacks, or thread scheduling yet.

## Selection and module path

The module is loaded only when the runtime receives:

```text
--mod-profile=team-warfare
```

Without that argument, the runtime does not probe for or load Team Warfare. When selected, the
Windows x64 runtime requires this file relative to `WiiCompiled.exe`:

```text
mods/team-warfare/TeamWarfare.dll
```

A missing or incompatible DLL is a launch error rather than a silent fallback to vanilla.

## Required exports

The DLL must export these exact C-linkage names using the platform's default x64 calling convention:

```cpp
extern "C" __declspec(dllexport)
std::int32_t TW_Initialize(const TeamWarfareModule::HostApi* host);

extern "C" __declspec(dllexport)
void TW_Shutdown();
```

`TW_Initialize` returns zero on success and non-zero on failure. `TW_Shutdown` is called exactly
once after a successful initialization, before the module is unloaded. Both exports are required.

The `HostApi` structure has a `structSize`, `abiVersion` (currently 1), platform identifier,
runtime version string, and a logging callback. The DLL must validate `structSize` and
`abiVersion` before using the structure. The callback and runtime version pointer are valid only
for the lifetime of the loaded module.

Severity values for the logging callback are 1 = info, 2 = warning, 3 = error. The callback is
synchronous; the DLL must not retain the message pointer.

## Current limitations

- Windows x64 only.
- Lifecycle and logging only; no gameplay integration yet.
- No hot reload. The DLL is loaded once per process and unloaded during normal shutdown or
  exception unwinding.
- Exceptions must not cross the exported C ABI. `TW_Initialize` must catch its own exceptions
  and return a non-zero status; `TW_Shutdown` must not throw.
- Do not call WiiCompiled internal functions or access guest memory directly. A future ABI
  revision will define explicitly bounded and versioned services for those operations.
