#include "team_warfare_task_dispatcher.h"

#include <array>
#include <cstddef>
#include <iostream>
#include <stdexcept>

namespace {
using TeamWarfareModule::TaskDispatcher;
using TeamWarfareModule::TaskQueue;

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

struct RecordContext {
    std::array<int, 16> values{};
    std::size_t count = 0;
};

struct RecordItem {
    RecordContext* context;
    int expected;
};

void Record(void* raw) {
    auto& item = *static_cast<RecordItem*>(raw);
    item.context->values[item.context->count++] = item.expected;
}

struct ReentrantContext { TaskDispatcher* dispatcher; std::size_t nestedDispatch = 99; };
void ReentrantCallback(void* raw) {
    auto& context = *static_cast<ReentrantContext*>(raw);
    context.nestedDispatch = context.dispatcher->Dispatch();
}

void ThrowingCallback(void*) { throw std::runtime_error("test exception"); }

void TestBoundedFifoDispatch() {
    TaskDispatcher dispatcher;
    RecordContext context;
    std::array<RecordItem, 10> items{};
    TaskQueue::TaskId id = 0;
    for (int i = 0; i < 10; ++i) {
        items[static_cast<std::size_t>(i)] = RecordItem{&context, i + 1};
        Require(dispatcher.Submit(&Record, &items[static_cast<std::size_t>(i)], &id) ==
                    TaskQueue::SubmitResult::Accepted,
                "submission failed");
    }

    Require(dispatcher.Dispatch() == TaskDispatcher::kMaxTasksPerOpportunity,
            "dispatch did not respect its per-opportunity limit");
    Require(context.count == TaskDispatcher::kMaxTasksPerOpportunity,
            "incorrect number of callbacks executed");
    Require(dispatcher.PendingCount() == 2, "dispatch removed too many or too few tasks");
    Require(dispatcher.Dispatch() == 2, "remaining tasks were not dispatched");
    Require(context.count == 10, "not all callbacks executed");
    for (std::size_t i = 0; i < context.count; ++i)
        Require(context.values[i] == static_cast<int>(i + 1), "callback order changed");
}

void TestReentrancyAndExceptionContainment() {
    TaskDispatcher dispatcher;
    ReentrantContext reentrant{&dispatcher};
    TaskQueue::TaskId id = 0;
    Require(dispatcher.Submit(&ReentrantCallback, &reentrant, &id) == TaskQueue::SubmitResult::Accepted,
            "reentrant callback submission failed");
    Require(dispatcher.Dispatch() == 1, "outer dispatch failed");
    Require(reentrant.nestedDispatch == 0, "recursive dispatch was not rejected");

    Require(dispatcher.Submit(&ThrowingCallback, nullptr, &id) == TaskQueue::SubmitResult::Accepted,
            "throwing callback submission failed");
    Require(dispatcher.Dispatch() == 1, "throwing callback escaped dispatcher containment");
}

void TestShutdown() {
    TaskDispatcher dispatcher;
    TaskQueue::TaskId id = 0;
    for (int i = 0; i < 3; ++i)
        Require(dispatcher.Submit(&ThrowingCallback, nullptr, &id) == TaskQueue::SubmitResult::Accepted,
                "shutdown fixture submission failed");
    Require(dispatcher.Shutdown() == 3, "shutdown did not cancel pending callbacks");
    Require(dispatcher.GetState() == TaskQueue::State::Stopped, "dispatcher did not stop");
    Require(dispatcher.Submit(&ThrowingCallback, nullptr, &id) == TaskQueue::SubmitResult::NotRunning,
            "dispatcher accepted work after shutdown");
    Require(dispatcher.Dispatch() == 0, "stopped dispatcher executed work");
}
}

int main() {
    try {
        TestBoundedFifoDispatch();
        TestReentrancyAndExceptionContainment();
        TestShutdown();
        std::cout << "Team Warfare task dispatcher tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Team Warfare task dispatcher tests failed: " << error.what() << '\n';
        return 1;
    }
}
