# Minimal Team Warfare test DLL (ABI v3)

This is a lifecycle smoke-test module, not Team Warfare gameplay code. It validates the exact ABI v1 exports expected by the WiiCompiled M1 loader.

## Build

1. Apply the M1 runtime patch and build WiiCompiled.
2. Open PowerShell in this folder.
3. Run:

   ```powershell
   .\Build-TestDLL.ps1 -WiiCompiledRoot "C:\Users\lucas\source\repos\Wiicompiled"
   ```

The script automatically uses the pinned LLVM-MinGW, CMake and Ninja tools under `Launcher\artifacts\portable-tools` in your WiiCompiled checkout. It deliberately does not use CMake or MinGW from PATH, so devkitPro MSYS cannot accidentally select a 32-bit compiler. Run `Launcher\Prepare-PortableTools.ps1` first if those tools are missing. You can override the tool directory with `-Toolkit` if needed.

The output is written to:

```text
<WiiCompiledRoot>\mods\team-warfare\TeamWarfare.dll
```

## Expected test

Launch WiiCompiled using the Team Warfare profile. The runtime should print messages similar to:

```text
[team-warfare][info] Minimal Team Warfare test DLL initialized.
[team-warfare][info] Host runtime version string is available.
```

On normal runtime shutdown, it should print:

```text
[team-warfare][info] Minimal Team Warfare test DLL shutting down.
```

Then launch vanilla (without `--mod-profile=team-warfare`). The DLL should not be loaded and none of its messages should appear.

## Important

- Build for Windows x64, not x86 or ARM64.
- Keep this test DLL separate from the proprietary Team Warfare Core.
- Do not add guest-memory access or game hooks here. This test only validates load, ABI handshake, host logging and shutdown.
- `TW_Initialize` and `TW_Shutdown` are `noexcept`; no exception crosses the C ABI.


## ABI v3 guest-memory and task-scheduling smoke test

The test module now requires ABI v2 and checks the host-provided read-only scalar callbacks. It attempts a read at guest address `0x80000000` and a second read at `0x08000000`; the latter lies in an unmapped gap in the current Wii guest memory map. The module does not retain guest pointers or write guest memory.


The ABI v3 test also submits one task during `TW_Initialize`. When the runtime reaches an eligible guest-thread wait service point, the callback logs `Scheduled task executed on the guest execution thread.` This is an integration smoke test of actual callback dispatch, not a per-frame scheduling guarantee. Rebuild this DLL against the v3 header before launching the updated runtime.
