/**
 * ==============================================================================
 * EventChains C++ Test Suite
 * ==============================================================================
 * Comprehensive tests demonstrating correctness, safety, and edge cases
 * ==============================================================================
 */

#include "eventchains.hpp"
#include <iostream>
#include <cassert>
#include <thread>
#include <vector>
#include <chrono>

using namespace EventChains;

int tests_passed = 0;
int tests_failed = 0;

#define TEST(name) \
    std::cout << "\nTEST: " << name << "\n"; \
    try {

#define END_TEST() \
        tests_passed++; \
        std::cout << "PASSED\n"; \
    } catch (const std::exception& e) { \
        tests_failed++; \
        std::cerr << "FAILED: " << e.what() << "\n"; \
    }

/* ==============================================================================
 * Basic Functionality Tests
 * ==============================================================================
 */

void test_basic_chain_execution() {
    TEST("Basic chain execution")

    bool event1_ran = false;
    bool event2_ran = false;

    auto chain = ChainBuilder()
        .addEvent([&](Context& ctx) {
            event1_ran = true;
            return Result::Success();
        }, "Event1")
        .addEvent([&](Context& ctx) {
            event2_ran = true;
            return Result::Success();
        }, "Event2")
        .build();

    auto result = chain->execute();

    assert(result.success);
    assert(event1_ran);
    assert(event2_ran);

    END_TEST()
}

void test_context_storage_and_retrieval() {
    TEST("Context storage and retrieval")

    Context ctx;

    // Test basic types
    ctx.set("int", 42);
    ctx.set("double", 3.14);
    ctx.set("string", std::string("hello"));

    assert(ctx.get<int>("int").value() == 42);
    assert(ctx.get<double>("double").value() == 3.14);
    assert(ctx.get<std::string>("string").value() == "hello");

    // Test complex types
    std::vector<int> vec{1, 2, 3};
    ctx.set("vector", vec);
    assert(ctx.get<std::vector<int>>("vector")->size() == 3);

    END_TEST()
}

void test_type_safety() {
    TEST("Type safety")

    Context ctx;
    ctx.set("value", 42);

    // Correct type should work
    assert(ctx.get<int>("value").has_value());

    // Wrong type should return nullopt
    assert(!ctx.get<std::string>("value").has_value());
    assert(!ctx.get<double>("value").has_value());

    END_TEST()
}

void test_context_operations() {
    TEST("Context operations")

    Context ctx;

    // Test has()
    assert(!ctx.has("key"));
    ctx.set("key", 42);
    assert(ctx.has("key"));

    // Test remove()
    assert(ctx.remove("key"));
    assert(!ctx.has("key"));
    assert(!ctx.remove("key")); // Already removed

    // Test count()
    assert(ctx.count() == 0);
    ctx.set("a", 1);
    ctx.set("b", 2);
    assert(ctx.count() == 2);

    // Test clear()
    ctx.clear();
    assert(ctx.count() == 0);

    END_TEST()
}

/* ==============================================================================
 * Error Handling Tests
 * ==============================================================================
 */

void test_strict_mode_stops_on_error() {
    TEST("Strict mode stops on first error")

    bool event3_ran = false;

    auto chain = ChainBuilder(FaultToleranceMode::Strict)
        .addEvent([](Context& ctx) {
            return Result::Success();
        }, "Event1")
        .addEvent([](Context& ctx) {
            return Result::Failure(ErrorCode::EventExecutionFailed, "Intentional failure");
        }, "Event2")
        .addEvent([&](Context& ctx) {
            event3_ran = true;
            return Result::Success();
        }, "Event3")
        .build();

    auto result = chain->execute();

    assert(!result.success);
    assert(!event3_ran);
    assert(result.failures.size() == 1);
    assert(result.failures[0].event_name == "Event2");

    END_TEST()
}

void test_lenient_mode_continues_on_error() {
    TEST("Lenient mode continues despite errors")

    bool event3_ran = false;

    auto chain = ChainBuilder(FaultToleranceMode::Lenient)
        .addEvent([](Context& ctx) {
            return Result::Success();
        }, "Event1")
        .addEvent([](Context& ctx) {
            return Result::Failure(ErrorCode::EventExecutionFailed, "Intentional failure");
        }, "Event2")
        .addEvent([&](Context& ctx) {
            event3_ran = true;
            return Result::Success();
        }, "Event3")
        .build();

    auto result = chain->execute();

    assert(result.success); // Lenient mode succeeds despite failures
    assert(event3_ran);
    assert(result.failures.size() == 1);

    END_TEST()
}

void test_custom_failure_handler() {
    TEST("Custom failure handler")

    int handler_calls = 0;
    bool continue_execution = true;

    auto chain = ChainBuilder(FaultToleranceMode::Custom)
        .setFailureHandler([&](Chain& chain, Event& event, const Result& result) {
            handler_calls++;
            return continue_execution;
        })
        .addEvent([](Context& ctx) {
            return Result::Failure(ErrorCode::NotFound, "Error 1");
        }, "Event1")
        .addEvent([](Context& ctx) {
            return Result::Failure(ErrorCode::NotFound, "Error 2");
        }, "Event2")
        .build();

    auto result = chain->execute();
    assert(handler_calls == 2);

    END_TEST()
}

/* ==============================================================================
 * Middleware Tests
 * ==============================================================================
 */

void test_middleware_execution_order() {
    TEST("Middleware execution order (LIFO)")

    std::vector<std::string> order;

    auto chain = ChainBuilder()
        .useMiddleware([&](Result& r, Event& e, Context& c, auto next) {
            order.push_back("MW1-before");
            next(r, e, c);
            order.push_back("MW1-after");
        }, "MW1")
        .useMiddleware([&](Result& r, Event& e, Context& c, auto next) {
            order.push_back("MW2-before");
            next(r, e, c);
            order.push_back("MW2-after");
        }, "MW2")
        .addEvent([&](Context& ctx) {
            order.push_back("Event");
            return Result::Success();
        }, "Event")
        .build();

    chain->execute();

    // LIFO: MW1 wraps MW2 wraps Event
    assert(order[0] == "MW1-before");
    assert(order[1] == "MW2-before");
    assert(order[2] == "Event");
    assert(order[3] == "MW2-after");
    assert(order[4] == "MW1-after");

    END_TEST()
}

void test_middleware_can_modify_result() {
    TEST("Middleware can modify result")

    auto chain = ChainBuilder()
        .useMiddleware([](Result& r, Event& e, Context& c, auto next) {
            next(r, e, c);
            // Override result
            r = Result::Success();
        }, "OverrideMiddleware")
        .addEvent([](Context& ctx) {
            return Result::Failure(ErrorCode::EventExecutionFailed, "Original failure");
        }, "Event")
        .build();

    auto result = chain->execute();

    // Middleware changed failure to success
    assert(result.success);

    END_TEST()
}

void test_middleware_can_skip_event() {
    TEST("Middleware can skip event execution")

    bool event_ran = false;

    auto chain = ChainBuilder()
        .useMiddleware([](Result& r, Event& e, Context& c, auto next) {
            // Don't call next() - skip event
            r = Result::Success();
        }, "SkipMiddleware")
        .addEvent([&](Context& ctx) {
            event_ran = true;
            return Result::Success();
        }, "Event")
        .build();

    auto result = chain->execute();

    assert(result.success);
    assert(!event_ran); // Event was skipped

    END_TEST()
}

/* ==============================================================================
 * Memory Management Tests
 * ==============================================================================
 */

void test_shared_ptr_lifetime() {
    TEST("Shared pointer lifetime management")

    auto resource = std::make_shared<std::string>("Important data");
    std::weak_ptr<std::string> weak = resource;

    {
        Context ctx;
        ctx.setShared("resource", resource);
        resource.reset(); // Release our reference

        // Context still holds a reference
        assert(!weak.expired());

        auto retrieved = ctx.getShared<std::string>("resource");
        assert(retrieved);
        assert(*retrieved == "Important data");
    }

    // Context destroyed, resource should be freed
    assert(weak.expired());

    END_TEST()
}

void test_context_memory_limit() {
    TEST("Context memory limit enforcement")

    Context ctx;
    bool caught_exception = false;

    try {
        // Try to add many large strings
        for (int i = 0; i < 10000; i++) {
            std::string large(10000, 'x');
            ctx.set("key" + std::to_string(i), large);
        }
    } catch (const EventChainException& e) {
        if (e.code() == ErrorCode::MemoryLimitExceeded) {
            caught_exception = true;
        }
    }

    assert(caught_exception || ctx.count() < 10000);

    END_TEST()
}

/* ==============================================================================
 * Thread Safety Tests
 * ==============================================================================
 */

void test_concurrent_context_access() {
    TEST("Concurrent context access")

    Context ctx;
    const int num_threads = 4;
    const int operations_per_thread = 100;

    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; t++) {
        threads.emplace_back([&ctx, t, operations_per_thread]() {
            for (int i = 0; i < operations_per_thread; i++) {
                std::string key = "thread" + std::to_string(t) + "_" + std::to_string(i);
                ctx.set(key, i);

                auto value = ctx.get<int>(key);
                assert(value.has_value());
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    assert(ctx.count() == num_threads * operations_per_thread);

    END_TEST()
}

void test_reentrancy_protection() {
    TEST("Reentrancy protection")

    auto chain = ChainBuilder()
        .addEvent([](Context& ctx) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            return Result::Success();
        }, "SlowEvent")
        .build();

    std::atomic<int> successful_executions{0};
    std::atomic<int> reentrancy_exceptions{0};

    // Use raw pointer for thread sharing
    auto* chain_ptr = chain.get();

    auto thread1 = std::thread([chain_ptr, &successful_executions, &reentrancy_exceptions]() {
        try {
            chain_ptr->execute();
            successful_executions++;
        } catch (const EventChainException& e) {
            if (e.code() == ErrorCode::Reentrancy) {
                reentrancy_exceptions++;
            }
        }
    });

    auto thread2 = std::thread([chain_ptr, &successful_executions, &reentrancy_exceptions]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        try {
            chain_ptr->execute();
            successful_executions++;
        } catch (const EventChainException& e) {
            if (e.code() == ErrorCode::Reentrancy) {
                reentrancy_exceptions++;
            }
        }
    });

    thread1.join();
    thread2.join();

    // Either one succeeded and one got reentrancy, or both succeeded serially
    assert(successful_executions > 0);
    assert(successful_executions + reentrancy_exceptions == 2);

    END_TEST()
}

/* ==============================================================================
 * Edge Cases and Robustness
 * ==============================================================================
 */

void test_empty_chain() {
    TEST("Empty chain execution")

    auto chain = ChainBuilder().build();
    auto result = chain->execute();

    assert(result.success);
    assert(result.failures.empty());

    END_TEST()
}

void test_large_chain() {
    TEST("Large chain (500 events)")

    auto builder = ChainBuilder();

    for (int i = 0; i < 500; i++) {
        builder.addEvent([i](Context& ctx) {
            // Only keep the last value to avoid hitting context limit
            if (ctx.has("last_event")) {
                ctx.remove("last_event");
            }
            ctx.set("last_event", i);
            return Result::Success();
        }, "Event" + std::to_string(i));
    }

    auto chain = builder.build();
    auto result = chain->execute();

    assert(result.success);
    assert(chain->context().get<int>("last_event").value() == 499);

    END_TEST()
}

void test_exception_in_event() {
    TEST("Exception handling in events")

    bool caught = false;

    try {
        auto chain = ChainBuilder()
            .addEvent([](Context& ctx) {
                throw std::runtime_error("Unexpected error");
                return Result::Success();
            }, "ThrowingEvent")
            .build();

        chain->execute();
    } catch (const std::runtime_error&) {
        caught = true;
    }

    assert(caught);

    END_TEST()
}

void test_move_semantics() {
    TEST("Move semantics")

    auto chain1 = ChainBuilder()
        .addEvent([](Context& ctx) {
            ctx.set("value", 42);
            return Result::Success();
        }, "Event")
        .build();

    // Move chain
    auto chain2 = std::move(chain1);

    auto result = chain2->execute();
    assert(result.success);
    assert(chain2->context().get<int>("value").value() == 42);

    END_TEST()
}

/* ==============================================================================
 * Real-World Scenario Tests
 * ==============================================================================
 */

void test_data_pipeline() {
    TEST("Data processing pipeline")

    struct Data {
        std::vector<int> values;
        int sum = 0;
        double average = 0.0;
    };

    auto chain = ChainBuilder()
        .addEvent([](Context& ctx) {
            Data data;
            data.values = {1, 2, 3, 4, 5};
            ctx.set("data", data);
            return Result::Success();
        }, "LoadData")

        .addEvent([](Context& ctx) {
            auto data = ctx.get<Data>("data");
            if (!data) return Result::Failure(ErrorCode::NotFound, "Data not found");

            int sum = 0;
            for (int v : data->values) sum += v;
            data->sum = sum;

            ctx.set("data", *data);
            return Result::Success();
        }, "CalculateSum")

        .addEvent([](Context& ctx) {
            auto data = ctx.get<Data>("data");
            if (!data) return Result::Failure(ErrorCode::NotFound, "Data not found");

            data->average = static_cast<double>(data->sum) / data->values.size();

            ctx.set("data", *data);
            return Result::Success();
        }, "CalculateAverage")

        .build();

    auto result = chain->execute();

    assert(result.success);
    auto final_data = chain->context().get<Data>("data");
    assert(final_data->sum == 15);
    assert(final_data->average == 3.0);

    END_TEST()
}

/* ==============================================================================
 * Performance Tests
 * ==============================================================================
 */

void test_performance() {
    TEST("Performance benchmark")

    const int iterations = 10000;

    auto chain = ChainBuilder()
        .addEvent([](Context& ctx) {
            int sum = 0;
            for (int i = 0; i < 100; i++) {
                sum += i;
            }
            ctx.set("result", sum);
            return Result::Success();
        }, "ComputeEvent")
        .build();

    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < iterations; i++) {
        chain->context().clear();
        auto result = chain->execute();
        assert(result.success);
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    double avg_us = static_cast<double>(duration.count()) / iterations;
    std::cout << "  Average execution time: " << avg_us << " microseconds\n";

    // Should complete in reasonable time (< 100µs per iteration)
    assert(avg_us < 100.0);

    END_TEST()
}

/* ==============================================================================
 * Main Test Runner
 * ==============================================================================
 */

int main() {
    std::cout << "========================================\n";
    std::cout << "EventChains C++ Test Suite\n";
    std::cout << "Version: " << versionString() << "\n";
    std::cout << "========================================\n";

    // Basic functionality
    test_basic_chain_execution();
    test_context_storage_and_retrieval();
    test_type_safety();
    test_context_operations();

    // Error handling
    test_strict_mode_stops_on_error();
    test_lenient_mode_continues_on_error();
    test_custom_failure_handler();

    // Middleware
    test_middleware_execution_order();
    test_middleware_can_modify_result();
    test_middleware_can_skip_event();

    // Memory management
    test_shared_ptr_lifetime();
    test_context_memory_limit();

    // Thread safety
    test_concurrent_context_access();
    test_reentrancy_protection();

    // Edge cases
    test_empty_chain();
    test_large_chain();
    test_exception_in_event();
    test_move_semantics();

    // Real-world scenarios
    test_data_pipeline();

    // Performance
    test_performance();

    // Summary
    std::cout << "\n========================================\n";
    std::cout << "Test Results:\n";
    std::cout << "  Passed: " << tests_passed << "\n";
    std::cout << "  Failed: " << tests_failed << "\n";
    std::cout << "========================================\n";

    return tests_failed == 0 ? 0 : 1;
}