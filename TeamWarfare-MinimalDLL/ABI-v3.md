# Team Warfare Native Module ABI v3

ABI v3 extends ABI v2 with a bounded task-scheduling service. The runtime currently requires an exact ABI version match and a `HostApi::structSize` large enough for the complete v3 structure. ABI v2 modules must be rebuilt against the v3 header.

## Host API additions

`HostApi` embeds `TaskSchedulingApi` by value, so a module may copy the complete `HostApi` during `TW_Initialize`. The scheduling API contains a context pointer and `schedule` function.

```cpp
using TaskCallback = void (*)(void* userData);
using ScheduleTaskFunction = std::int32_t (*)(void*, TaskCallback, void*, std::uint64_t*);
```

A successful submission returns `TaskSubmitStatus::Accepted` (0) and writes a nonzero 64-bit task ID. Other statuses are `InvalidCallback` (1), `QueueFull` (2), `NotRunning` (3), and `InvalidIdOutput` (4). The host queue is bounded to 64 pending tasks.

## Execution contract

- Submission is thread-safe and may be made from module-owned producer threads.
- The callback is executed synchronously on the WiiCompiled guest-execution host thread at an eligible `GuestWait::ServiceGuestTiming()` opportunity.
- At most eight callbacks execute per dispatch opportunity. FIFO order is preserved among accepted pending tasks.
- Callbacks must be short and non-blocking. They must not call guest fiber APIs, invoke translated guest functions, block waiting for guest work, or assume a guest CPU context is exposed.
- The host does not own `userData`. The module must keep it valid until callback execution or until module shutdown begins. Pending tasks are cancelled when the runtime dispatcher shuts down.
- Do not unload the DLL or destroy callback code while the runtime may still dispatch it. The host shuts down the dispatcher before unloading the module.
- A callback must not allow a C++ exception to cross the ABI boundary. The runtime contains escaping exceptions as a last-resort safeguard.

The scheduler is opportunistic, not a frame callback: it runs when an eligible wait service point is reached. It does not guarantee one callback per frame or a maximum wall-clock latency.

## Still unavailable

ABI v3 does not expose guest-memory writes, raw guest pointers, CPU contexts, translated function invocation, hook registration, task cancellation by ID, or completion/future handles.
