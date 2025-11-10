/**
 * ==============================================================================
 * EventChains C++ Examples
 * ==============================================================================
 * Demonstrates the modern C++ API with RAII, lambdas, and type safety
 * ==============================================================================
 */

#include "eventchains.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <chrono>

using namespace EventChains;

/* ==============================================================================
 * Example 1: Basic Chain with Lambdas
 * ==============================================================================
 */
void basicChainExample() {
    std::cout << "\n=== Basic Chain Example ===\n";

    auto chain = ChainBuilder()
        .addEvent([](Context& ctx) {
            std::cout << "Event 1: Initializing...\n";
            ctx.set("counter", 0);
            return Result::Success();
        }, "Initialize")

        .addEvent([](Context& ctx) {
            std::cout << "Event 2: Processing...\n";
            auto counter = ctx.get<int>("counter").value_or(0);
            ctx.set("counter", counter + 10);
            return Result::Success();
        }, "Process")

        .addEvent([](Context& ctx) {
            std::cout << "Event 3: Finalizing...\n";
            auto counter = ctx.get<int>("counter").value_or(0);
            std::cout << "Final counter value: " << counter << "\n";
            return Result::Success();
        }, "Finalize")

        .build();

    auto result = chain->execute();
    std::cout << "Chain result: " << (result.success ? "SUCCESS" : "FAILURE") << "\n";
}

/* ==============================================================================
 * Example 2: Type-Safe Context with Complex Types
 * ==============================================================================
 */
struct UserData {
    std::string name;
    int age;
    std::vector<std::string> tags;
};

void typeSafeContextExample() {
    std::cout << "\n=== Type-Safe Context Example ===\n";

    auto chain = ChainBuilder()
        .addEvent([](Context& ctx) {
            UserData user{"Alice", 30, {"developer", "rust", "c++"}};
            ctx.set("user", user);

            // Can also store shared pointers directly
            auto scores = std::make_shared<std::vector<int>>(std::vector{95, 87, 92});
            ctx.setShared("scores", scores);

            return Result::Success();
        }, "SetupData")

        .addEvent([](Context& ctx) {
            // Type-safe retrieval with std::optional
            if (auto user = ctx.get<UserData>("user")) {
                std::cout << "User: " << user->name << ", Age: " << user->age << "\n";
                std::cout << "Tags: ";
                for (const auto& tag : user->tags) {
                    std::cout << tag << " ";
                }
                std::cout << "\n";
            }

            // Shared pointer retrieval
            if (auto scores = ctx.getShared<std::vector<int>>("scores")) {
                std::cout << "Scores: ";
                for (int score : *scores) {
                    std::cout << score << " ";
                }
                std::cout << "\n";
            }

            return Result::Success();
        }, "ProcessData")

        .build();

    auto result = chain->execute();
    std::cout << "Chain result: " << (result ? "SUCCESS" : "FAILURE") << "\n";
}

/* ==============================================================================
 * Example 3: Middleware Pipeline
 * ==============================================================================
 */
void middlewareExample() {
    std::cout << "\n=== Middleware Pipeline Example ===\n";

    auto chain = ChainBuilder()
        // Timing middleware
        .useMiddleware([](Result& result, Event& event, Context& ctx, auto next) {
            auto start = std::chrono::high_resolution_clock::now();

            std::cout << "[Timer] Starting event: " << event.name() << "\n";
            next(result, event, ctx);

            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
            std::cout << "[Timer] Event '" << event.name() << "' took "
                      << duration.count() << " µs\n";
        }, "TimingMiddleware")

        // Logging middleware
        .useMiddleware([](Result& result, Event& event, Context& ctx, auto next) {
            std::cout << "[Logger] Before: " << event.name() << "\n";
            next(result, event, ctx);
            std::cout << "[Logger] After: " << event.name()
                      << " (status: " << (result.success ? "OK" : "FAILED") << ")\n";
        }, "LoggingMiddleware")

        // Validation middleware
        .useMiddleware([](Result& result, Event& event, Context& ctx, auto next) {
            if (!ctx.has("validated")) {
                ctx.set("validated", true);
            }
            next(result, event, ctx);
        }, "ValidationMiddleware")

        .addEvent([](Context& ctx) {
            std::cout << "  --> Executing business logic\n";
            // Simulate some work
            int sum = 0;
            for (int i = 0; i < 1000; i++) {
                sum += i;
            }
            ctx.set("result", sum);
            return Result::Success();
        }, "BusinessLogic")

        .build();

    auto result = chain->execute();
    std::cout << "Final result: " << (result ? "SUCCESS" : "FAILURE") << "\n";
}

/* ==============================================================================
 * Example 4: Error Handling with Fault Tolerance
 * ==============================================================================
 */
void errorHandlingExample() {
    std::cout << "\n=== Error Handling Example ===\n";

    // Strict mode - stops on first error
    std::cout << "\n--- STRICT MODE ---\n";
    auto strict_chain = ChainBuilder(FaultToleranceMode::Strict)
        .addEvent([](Context& ctx) {
            std::cout << "Event 1: Success\n";
            return Result::Success();
        }, "Event1")

        .addEvent([](Context& ctx) {
            std::cout << "Event 2: Failing!\n";
            return Result::Failure(ErrorCode::EventExecutionFailed, "Intentional failure");
        }, "Event2")

        .addEvent([](Context& ctx) {
            std::cout << "Event 3: This won't run\n";
            return Result::Success();
        }, "Event3")

        .build();

    auto result = strict_chain->execute();
    std::cout << "Result: " << (result ? "SUCCESS" : "FAILURE") << "\n";
    std::cout << "Failures: " << result.failures.size() << "\n";
    for (const auto& failure : result.failures) {
        std::cout << "  - " << failure.event_name << ": " << failure.error_message << "\n";
    }

    // Lenient mode - continues despite errors
    std::cout << "\n--- LENIENT MODE ---\n";
    auto lenient_chain = ChainBuilder(FaultToleranceMode::Lenient)
        .addEvent([](Context& ctx) {
            std::cout << "Event 1: Success\n";
            return Result::Success();
        }, "Event1")

        .addEvent([](Context& ctx) {
            std::cout << "Event 2: Failing!\n";
            return Result::Failure(ErrorCode::EventExecutionFailed, "Intentional failure");
        }, "Event2")

        .addEvent([](Context& ctx) {
            std::cout << "Event 3: This WILL run\n";
            return Result::Success();
        }, "Event3")

        .build();

    result = lenient_chain->execute();
    std::cout << "Result: " << (result ? "SUCCESS" : "FAILURE") << "\n";
    std::cout << "Failures: " << result.failures.size() << "\n";
}

/* ==============================================================================
 * Example 5: Custom Failure Handler
 * ==============================================================================
 */
void customFailureHandlerExample() {
    std::cout << "\n=== Custom Failure Handler Example ===\n";

    auto chain = ChainBuilder(FaultToleranceMode::Custom)
        .setFailureHandler([](Chain& chain, Event& event, const Result& result) {
            std::cout << "[Custom Handler] Event '" << event.name()
                      << "' failed: " << result.error_message << "\n";

            // Continue if it's a specific error code
            if (result.error_code == ErrorCode::NotFound) {
                std::cout << "[Custom Handler] Not found error is acceptable, continuing...\n";
                return true;
            }

            std::cout << "[Custom Handler] Critical error, stopping chain\n";
            return false;
        })

        .addEvent([](Context& ctx) {
            std::cout << "Event 1: Success\n";
            return Result::Success();
        }, "Event1")

        .addEvent([](Context& ctx) {
            std::cout << "Event 2: Not found error\n";
            return Result::Failure(ErrorCode::NotFound, "Item not found");
        }, "Event2")

        .addEvent([](Context& ctx) {
            std::cout << "Event 3: Running despite previous failure\n";
            return Result::Success();
        }, "Event3")

        .addEvent([](Context& ctx) {
            std::cout << "Event 4: Critical error\n";
            return Result::Failure(ErrorCode::EventExecutionFailed, "Critical failure");
        }, "Event4")

        .addEvent([](Context& ctx) {
            std::cout << "Event 5: Won't run\n";
            return Result::Success();
        }, "Event5")

        .build();

    auto result = chain->execute();
    std::cout << "Result: " << (result ? "SUCCESS" : "FAILURE") << "\n";
    std::cout << "Failures: " << result.failures.size() << "\n";
}

/* ==============================================================================
 * Example 6: Real-World Order Processing Pipeline
 * ==============================================================================
 */
struct Order {
    int id;
    double amount;
    std::string customer;
    bool validated = false;
    bool payment_processed = false;
    bool inventory_reserved = false;
};

void orderProcessingExample() {
    std::cout << "\n=== Order Processing Pipeline ===\n";

    auto chain = ChainBuilder(FaultToleranceMode::Lenient)
        // Audit middleware
        .useMiddleware([](Result& result, Event& event, Context& ctx, auto next) {
            std::cout << "[Audit] Starting: " << event.name() << "\n";
            next(result, event, ctx);
            if (!result.success) {
                std::cout << "[Audit] FAILED: " << event.name() << "\n";
            }
        }, "AuditMiddleware")

        .addEvent([](Context& ctx) {
            Order order{123, 99.99, "alice@example.com"};
            ctx.set("order", order);
            std::cout << "Created order #" << order.id << "\n";
            return Result::Success();
        }, "CreateOrder")

        .addEvent([](Context& ctx) {
            auto order = ctx.get<Order>("order");
            if (!order) {
                return Result::Failure(ErrorCode::NotFound, "Order not found");
            }

            if (order->amount <= 0) {
                return Result::Failure(ErrorCode::InvalidParameter, "Invalid amount");
            }

            order->validated = true;
            ctx.set("order", *order);
            std::cout << "Order validated\n";
            return Result::Success();
        }, "ValidateOrder")

        .addEvent([](Context& ctx) {
            auto order = ctx.get<Order>("order");
            if (!order) {
                return Result::Failure(ErrorCode::NotFound, "Order not found");
            }

            // Simulate payment processing
            std::cout << "Processing payment of $" << order->amount << "\n";
            order->payment_processed = true;
            ctx.set("order", *order);
            return Result::Success();
        }, "ProcessPayment")

        .addEvent([](Context& ctx) {
            auto order = ctx.get<Order>("order");
            if (!order) {
                return Result::Failure(ErrorCode::NotFound, "Order not found");
            }

            std::cout << "Reserving inventory for order #" << order->id << "\n";
            order->inventory_reserved = true;
            ctx.set("order", *order);
            return Result::Success();
        }, "ReserveInventory")

        .addEvent([](Context& ctx) {
            auto order = ctx.get<Order>("order");
            if (!order) {
                return Result::Failure(ErrorCode::NotFound, "Order not found");
            }

            if (order->validated && order->payment_processed && order->inventory_reserved) {
                std::cout << "Order #" << order->id << " completed successfully!\n";
                return Result::Success();
            } else {
                return Result::Failure(ErrorCode::EventExecutionFailed, "Order incomplete");
            }
        }, "FinalizeOrder")

        .build();

    auto result = chain->execute();
    std::cout << "\nOrder processing: " << (result ? "SUCCESS" : "FAILURE") << "\n";
    std::cout << "Total events: " << (result.failures.size() +
                                      (result.success ? 5 : result.failures.size())) << "\n";
    std::cout << "Failed events: " << result.failures.size() << "\n";
}

/* ==============================================================================
 * Example 7: Shared Resource Management
 * ==============================================================================
 */
void sharedResourceExample() {
    std::cout << "\n=== Shared Resource Management ===\n";

    // Create a shared resource
    auto database = std::make_shared<std::vector<std::string>>();
    database->push_back("Initial data");

    auto chain = ChainBuilder()
        .addEvent([database](Context& ctx) {
            // Share the database handle via context
            ctx.setShared("database", database);
            std::cout << "Database initialized\n";
            return Result::Success();
        }, "InitDatabase")

        .addEvent([](Context& ctx) {
            if (auto db = ctx.getShared<std::vector<std::string>>("database")) {
                db->push_back("Record 1");
                db->push_back("Record 2");
                std::cout << "Added 2 records\n";
            }
            return Result::Success();
        }, "InsertRecords")

        .addEvent([](Context& ctx) {
            if (auto db = ctx.getShared<std::vector<std::string>>("database")) {
                std::cout << "Database contains " << db->size() << " records:\n";
                for (const auto& record : *db) {
                    std::cout << "  - " << record << "\n";
                }
            }
            return Result::Success();
        }, "QueryRecords")

        .build();

    auto result = chain->execute();

    // Database is still accessible after chain execution
    std::cout << "\nAfter chain execution, database has " << database->size() << " records\n";
}

/* ==============================================================================
 * Main
 * ==============================================================================
 */
int main() {
    std::cout << "EventChains C++ Examples\n";
    std::cout << "Version: " << versionString() << "\n";
    std::cout << "========================================\n";

    try {
        basicChainExample();
        typeSafeContextExample();
        middlewareExample();
        errorHandlingExample();
        customFailureHandlerExample();
        orderProcessingExample();
        sharedResourceExample();

        std::cout << "\n========================================\n";
        std::cout << "All examples completed successfully!\n";

    } catch (const EventChainException& e) {
        std::cerr << "EventChain error: " << e.what() << "\n";
        std::cerr << "Error code: " << static_cast<int>(e.code()) << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}