#pragma once

#include "team_warfare_task_queue.h"

#include <atomic>
#include <cstddef>

namespace TeamWarfareModule {

// Executes queued native callbacks on the thread that calls Dispatch(). The
// runtime is responsible for calling Dispatch only from its guest execution
// thread and for shutting the dispatcher down after guest execution has ended.
class TaskDispatcher final {
public:
    static constexpr std::size_t kMaxTasksPerOpportunity = 8;

    TaskDispatcher() = default;
    TaskDispatcher(const TaskDispatcher&) = delete;
    TaskDispatcher& operator=(const TaskDispatcher&) = delete;

    TaskQueue::SubmitResult Submit(TaskQueue::Callback callback, void* userData,
                                   TaskQueue::TaskId* taskId) noexcept;

    // Runs at most maxTasks callbacks synchronously on the calling thread.
    // The queue mutex is never held while user code executes.
    std::size_t Dispatch(std::size_t maxTasks = kMaxTasksPerOpportunity) noexcept;

    // Must be called after guest execution and any dispatch opportunity have
    // returned. Rejects new submissions and cancels all pending tasks.
    std::size_t Shutdown() noexcept;

    TaskQueue::State GetState() const noexcept { return queue_.GetState(); }
    std::size_t PendingCount() const noexcept { return queue_.PendingCount(); }

private:
    TaskQueue queue_;
    std::atomic_flag dispatching_ = ATOMIC_FLAG_INIT;
};

// Process-wide runtime dispatcher. Its lifetime spans the translated guest
// entry point and is intentionally independent of guest fiber lifetimes.
TaskDispatcher& GetTaskDispatcher() noexcept;

} // namespace TeamWarfareModule
