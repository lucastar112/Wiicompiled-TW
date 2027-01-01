#include "team_warfare_task_queue.h"

namespace TeamWarfareModule {

TaskQueue::SubmitResult TaskQueue::Submit(Callback callback, void* userData,
                                          TaskId* taskId) noexcept {
    if (taskId == nullptr) return SubmitResult::InvalidIdOutput;
    *taskId = 0;
    if (callback == nullptr) return SubmitResult::InvalidCallback;

    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != State::Running) return SubmitResult::NotRunning;
    if (count_ == kCapacity) return SubmitResult::QueueFull;

    TaskId id = nextId_++;
    // Reserve zero as an invalid ID, including after unsigned wraparound.
    if (id == 0) id = nextId_++;

    const std::size_t tail = (head_ + count_) % kCapacity;
    tasks_[tail] = Task{id, callback, userData};
    ++count_;
    *taskId = id;
    return SubmitResult::Accepted;
}

bool TaskQueue::TryDequeue(Task* task) noexcept {
    if (task == nullptr) return false;

    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != State::Running || count_ == 0) return false;

    *task = tasks_[head_];
    tasks_[head_] = {};
    head_ = (head_ + 1) % kCapacity;
    --count_;
    return true;
}

std::size_t TaskQueue::BeginShutdown() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != State::Running) return 0;

    const std::size_t cancelled = count_;
    tasks_.fill({});
    head_ = 0;
    count_ = 0;
    state_ = State::Stopping;
    return cancelled;
}

bool TaskQueue::MarkStopped() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != State::Stopping || count_ != 0) return false;
    state_ = State::Stopped;
    return true;
}

TaskQueue::State TaskQueue::GetState() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

std::size_t TaskQueue::PendingCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return count_;
}

} // namespace TeamWarfareModule
