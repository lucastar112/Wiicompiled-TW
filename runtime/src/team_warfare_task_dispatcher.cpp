#include "team_warfare_task_dispatcher.h"

namespace TeamWarfareModule {

TaskQueue::SubmitResult TaskDispatcher::Submit(TaskQueue::Callback callback,
                                               void* userData,
                                               TaskQueue::TaskId* taskId) noexcept {
    return queue_.Submit(callback, userData, taskId);
}

std::size_t TaskDispatcher::Dispatch(std::size_t maxTasks) noexcept {
    if (maxTasks == 0 || dispatching_.test_and_set(std::memory_order_acquire)) {
        return 0;
    }

    struct DispatchGuard {
        std::atomic_flag& flag;
        ~DispatchGuard() { flag.clear(std::memory_order_release); }
    } guard{dispatching_};

    std::size_t dispatched = 0;
    TaskQueue::Task task;
    while (dispatched < maxTasks && queue_.TryDequeue(&task)) {
        // Native callbacks are a C ABI boundary and must not throw. Contain a
        // violating callback so an exception cannot unwind through the guest
        // runtime's wait/pump machinery.
        try {
            task.callback(task.userData);
        } catch (...) {
        }
        ++dispatched;
        task = {};
    }
    return dispatched;
}

std::size_t TaskDispatcher::Shutdown() noexcept {
    const std::size_t cancelled = queue_.BeginShutdown();
    // RuntimeMain calls Shutdown only after InvokeIndirectCpu has returned,
    // so no guest-thread dispatch can still be active here.
    (void)queue_.MarkStopped();
    return cancelled;
}

TaskDispatcher& GetTaskDispatcher() noexcept {
    static TaskDispatcher dispatcher;
    return dispatcher;
}

} // namespace TeamWarfareModule
