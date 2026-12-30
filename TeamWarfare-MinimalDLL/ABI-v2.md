# Team Warfare Native Module ABI v2

ABI v2 extends the lifecycle-only v1 host structure with checked, read-only guest-memory scalar access.

## Host API

`HostApi` contains the ABI version, platform, runtime version, logging callback and an embedded `GuestMemoryApi` value. The memory API is embedded by value so a module may copy `HostApi` during `TW_Initialize` without retaining a pointer to a temporary host structure.

`GuestMemoryApi` contains an opaque context and four synchronous callbacks:

- `read8(context, guestAddress, outValue)`
- `read16(context, guestAddress, outValue)`
- `read32(context, guestAddress, outValue)`
- `read64(context, guestAddress, outValue)`

Each callback returns `1` on success and `0` on failure. A null output pointer is rejected. On failure, the output value is set to zero when possible. WiiCompiled performs the guest-memory access and guest-endian conversion; modules must not reinterpret a guest address as a host pointer.

## Current limitations

- Read-only: there are no write callbacks.
- No raw guest-memory pointer is exposed.
- The callbacks are synchronous. There is not yet a scheduler, game-thread dispatch API, or cross-thread consistency guarantee. The test module calls them only during `TW_Initialize`; do not call them from background threads or retain assumptions about a stable snapshot.
- Translated function invocation and native hook registration are not part of ABI v2.
- Unmapped or otherwise inaccessible reads return failure rather than propagating a `Memory::AccessViolation` through the DLL boundary.

## Compatibility

The runtime requires `abiVersion == 2` and a `structSize` at least as large as the v2 `HostApi`. The test DLL must be rebuilt against the v2 header. ABI v1 modules are not accepted by this runtime build.

## Smoke test

The minimal DLL exercises all four scalar widths at `0x80000000` and verifies that `0x08000000` is rejected as unmapped under the current Wii memory map. These checks validate the API boundary only; they do not establish that arbitrary addresses are semantically safe to read at every point in gameplay.
