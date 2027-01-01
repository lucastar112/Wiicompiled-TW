#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace TeamWarfareModule {

// M1.3a: host-side task storage only. This class deliberately does not execute
// callbacks or interact with guest CPU/fiber state.
class TaskQueue final {
public:
    static constexpr std::size_t kCapacity = 64;

    using TaskId = std::uint64_t;
    using Callback = void (*)(void* userData);

    enum class State : std::uint8_t {
        Running,
        Stopping,
        Stopped,
    };

    enum class SubmitResult : std::uint8_t {
        Accepted,
        InvalidCallback,
        QueueFull,
        NotRunning,
        InvalidIdOutput,
    };

    struct Task {
        TaskId id = 0;
        Callback callback = nullptr;
        void* userData = nullptr;
    };

    TaskQueue() = default;
    TaskQueue(const TaskQueue&) = delete;
    TaskQueue& operator=(const TaskQueue&) = delete;

    // On success, writes a nonzero monotonically assigned ID to taskId.
    // The queue never takes ownership of userData.
    SubmitResult Submit(Callback callback, void* userData, TaskId* taskId) noexcept;

    // Removes the oldest task. Returns false when empty or no longer Running.
    bool TryDequeue(Task* task) noexcept;

    // Atomically stops accepting work and discards all pending tasks.
    // Returns the number of tasks cancelled by this transition.
    std::size_t BeginShutdown() noexcept;

    // Completes the lifecycle transition after the owner has quiesced any
    // dispatcher that may already have dequeued a task.
    bool MarkStopped() noexcept;

    State GetState() const noexcept;
    std::size_t PendingCount() const noexcept;

private:
    mutable std::mutex mutex_;
    std::array<Task, kCapacity> tasks_{};
    std::size_t head_ = 0;
    std::size_t count_ = 0;
    TaskId nextId_ = 1;
    State state_ = State::Running;
};

} // namespace TeamWarfareModule
