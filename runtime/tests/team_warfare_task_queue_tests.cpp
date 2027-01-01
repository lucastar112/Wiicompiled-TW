#include "team_warfare_task_queue.h"

#include <atomic>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <unordered_set>
#include <vector>

namespace {
using TeamWarfareModule::TaskQueue;

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void NoOp(void*) {}

void TestValidationAndFifo() {
    TaskQueue queue;
    TaskQueue::TaskId id = 99;
    Require(queue.Submit(nullptr, nullptr, &id) == TaskQueue::SubmitResult::InvalidCallback,
            "null callback was accepted");
    Require(id == 0, "failed submission did not clear the output ID");
    Require(queue.Submit(&NoOp, nullptr, nullptr) == TaskQueue::SubmitResult::InvalidIdOutput,
            "null ID output was accepted");

    TaskQueue::TaskId ids[3]{};
    for (int i = 0; i < 3; ++i) {
        Require(queue.Submit(&NoOp, reinterpret_cast<void*>(static_cast<std::uintptr_t>(i + 1)),
                             &ids[i]) == TaskQueue::SubmitResult::Accepted,
                "valid task submission failed");
        Require(ids[i] != 0, "accepted task received invalid ID");
    }
    Require(ids[0] < ids[1] && ids[1] < ids[2], "task IDs are not increasing");

    for (int i = 0; i < 3; ++i) {
        TaskQueue::Task task;
        Require(queue.TryDequeue(&task), "queued task could not be dequeued");
        Require(task.id == ids[i], "tasks were not dequeued in FIFO order");
        Require(task.userData == reinterpret_cast<void*>(static_cast<std::uintptr_t>(i + 1)),
                "task user data changed");
        Require(task.callback == &NoOp, "task callback changed");
    }
    TaskQueue::Task empty;
    Require(!queue.TryDequeue(&empty), "empty queue returned a task");
}

void TestCapacityAndWraparound() {
    TaskQueue queue;
    TaskQueue::TaskId ids[TaskQueue::kCapacity]{};
    for (std::size_t i = 0; i < TaskQueue::kCapacity; ++i) {
        Require(queue.Submit(&NoOp, nullptr, &ids[i]) == TaskQueue::SubmitResult::Accepted,
                "queue rejected a task before reaching capacity");
    }
    TaskQueue::TaskId rejected = 0;
    Require(queue.Submit(&NoOp, nullptr, &rejected) == TaskQueue::SubmitResult::QueueFull,
            "queue accepted a task beyond capacity");
    Require(rejected == 0, "queue-full submission returned a task ID");

    TaskQueue::Task task;
    Require(queue.TryDequeue(&task) && task.id == ids[0], "first full-queue task was not FIFO");
    TaskQueue::TaskId wrapped = 0;
    Require(queue.Submit(&NoOp, nullptr, &wrapped) == TaskQueue::SubmitResult::Accepted,
            "queue could not reuse a slot after dequeue");
    for (std::size_t i = 1; i < TaskQueue::kCapacity; ++i) {
        Require(queue.TryDequeue(&task) && task.id == ids[i], "ring wraparound broke FIFO order");
    }
    Require(queue.TryDequeue(&task) && task.id == wrapped, "wrapped task was not last");
}

void TestShutdown() {
    TaskQueue queue;
    TaskQueue::TaskId id = 0;
    for (int i = 0; i < 7; ++i)
        Require(queue.Submit(&NoOp, nullptr, &id) == TaskQueue::SubmitResult::Accepted,
                "shutdown fixture submission failed");

    Require(queue.BeginShutdown() == 7, "shutdown did not report all pending cancellations");
    Require(queue.GetState() == TaskQueue::State::Stopping, "queue did not enter Stopping");
    Require(queue.PendingCount() == 0, "shutdown left pending tasks");
    Require(queue.BeginShutdown() == 0, "repeated shutdown cancelled tasks twice");
    Require(queue.Submit(&NoOp, nullptr, &id) == TaskQueue::SubmitResult::NotRunning,
            "queue accepted work after shutdown began");
    TaskQueue::Task task;
    Require(!queue.TryDequeue(&task), "queue dequeued work after shutdown began");
    Require(queue.MarkStopped(), "queue could not enter Stopped");
    Require(queue.GetState() == TaskQueue::State::Stopped, "queue did not enter Stopped");
    Require(!queue.MarkStopped(), "queue accepted an invalid repeated stop transition");
}

void TestConcurrentProducers() {
    TaskQueue queue;
    constexpr int kProducerCount = 4;
    constexpr int kTasksPerProducer = 4000;
    std::atomic<int> accepted{0};
    std::atomic<int> rejected{0};
    std::vector<std::thread> producers;
    producers.reserve(kProducerCount);

    for (int producer = 0; producer < kProducerCount; ++producer) {
        producers.emplace_back([&] {
            for (int i = 0; i < kTasksPerProducer; ++i) {
                TaskQueue::TaskId id = 0;
                const auto result = queue.Submit(&NoOp, nullptr, &id);
                if (result == TaskQueue::SubmitResult::Accepted) {
                    Require(id != 0, "concurrent accepted task had invalid ID");
                    accepted.fetch_add(1, std::memory_order_relaxed);
                } else if (result == TaskQueue::SubmitResult::QueueFull) {
                    rejected.fetch_add(1, std::memory_order_relaxed);
                    --i; // Retry; the consumer will make room.
                    std::this_thread::yield();
                } else {
                    throw std::runtime_error("unexpected concurrent submission result");
                }
            }
        });
    }

    std::unordered_set<TaskQueue::TaskId> observed;
    observed.reserve(kProducerCount * kTasksPerProducer);
    while (static_cast<int>(observed.size()) < kProducerCount * kTasksPerProducer) {
        TaskQueue::Task task;
        if (queue.TryDequeue(&task)) {
            Require(task.id != 0, "consumer received invalid task ID");
            Require(observed.insert(task.id).second, "duplicate task ID observed");
        } else {
            std::this_thread::yield();
        }
        if (accepted.load(std::memory_order_relaxed) == kProducerCount * kTasksPerProducer &&
            observed.size() == static_cast<std::size_t>(accepted.load(std::memory_order_relaxed)))
            break;
    }
    for (auto& producer : producers) producer.join();
    TaskQueue::Task remaining;
    while (queue.TryDequeue(&remaining)) {
        Require(observed.insert(remaining.id).second, "duplicate task ID in final drain");
    }

    Require(accepted.load() == kProducerCount * kTasksPerProducer,
            "not all concurrent submissions were accepted");
    Require(observed.size() == static_cast<std::size_t>(kProducerCount * kTasksPerProducer),
            "consumer did not observe every accepted task");
    (void)rejected;
}
}

int main() {
    try {
        TestValidationAndFifo();
        TestCapacityAndWraparound();
        TestShutdown();
        TestConcurrentProducers();
        std::cout << "Team Warfare task queue tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Team Warfare task queue tests failed: " << error.what() << '\n';
        return 1;
    }
}
