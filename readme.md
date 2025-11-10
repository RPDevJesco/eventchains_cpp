# EventChains C++

Modern C++ implementation of EventChains - A universal design pattern for sequential workflows with composable middleware.

## Features

- **Modern C++17** - RAII, smart pointers, move semantics, lambdas
- **Type Safety** - Template-based type-safe context with `std::any` and `std::shared_ptr`
- **Zero Overhead** - Header-only library with inline optimizations
- **Exception Safety** - Strong exception guarantees with RAII
- **Thread Safety** - Built-in mutex protection for shared state
- **Fluent API** - Builder pattern for convenient chain construction
- **Middleware Pipeline** - Composable cross-cutting concerns with LIFO execution
- **Flexible Error Handling** - Multiple fault tolerance modes

## Quick Start

### Basic Example

```cpp
#include "eventchains.hpp"
#include <iostream>

using namespace EventChains;

int main() {
    auto chain = ChainBuilder()
        .addEvent([](Context& ctx) {
            std::cout << "Hello from Event 1\n";
            ctx.set("message", std::string("Hello, World!"));
            return Result::Success();
        }, "Event1")
        
        .addEvent([](Context& ctx) {
            auto msg = ctx.get<std::string>("message");
            std::cout << "Event 2 received: " << msg.value_or("nothing") << "\n";
            return Result::Success();
        }, "Event2")
        
        .build();
    
    auto result = chain->execute();
    std::cout << "Result: " << (result ? "SUCCESS" : "FAILURE") << "\n";
    
    return 0;
}
```

### Compile

```bash
g++ -std=c++17 -pthread -o myapp myapp.cpp
```

## Core Concepts

### 1. Context - Type-Safe Storage

The `Context` class provides thread-safe key-value storage with type safety:

```cpp
Context ctx;

// Store values with automatic type deduction
ctx.set("count", 42);
ctx.set("name", std::string("Alice"));
ctx.set("scores", std::vector<int>{95, 87, 92});

// Retrieve with type safety (returns std::optional)
if (auto count = ctx.get<int>("count")) {
    std::cout << "Count: " << *count << "\n";
}

// Store shared pointers for shared ownership
auto data = std::make_shared<UserData>();
ctx.setShared("user", data);

// Retrieve shared pointers
if (auto user = ctx.getShared<UserData>("user")) {
    user->name = "Bob";
}
```

### 2. Events - Business Logic

Events are the units of work in your chain:

```cpp
// Lambda-based event
auto event = std::make_unique<Event>([](Context& ctx) {
    // Your business logic here
    return Result::Success();
}, "MyEvent");

// Or using the builder
auto chain = ChainBuilder()
    .addEvent([](Context& ctx) {
        // Business logic
        return Result::Success();
    }, "EventName")
    .build();
```

### 3. Middleware - Cross-Cutting Concerns

Middleware wraps event execution for logging, timing, validation, etc:

```cpp
auto chain = ChainBuilder()
    // Timing middleware
    .useMiddleware([](Result& result, Event& event, Context& ctx, auto next) {
        auto start = std::chrono::high_resolution_clock::now();
        next(result, event, ctx);
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        std::cout << event.name() << " took " << duration.count() << " µs\n";
    }, "Timer")
    
    // Logging middleware
    .useMiddleware([](Result& result, Event& event, Context& ctx, auto next) {
        std::cout << "Before: " << event.name() << "\n";
        next(result, event, ctx);
        std::cout << "After: " << event.name() << "\n";
    }, "Logger")
    
    .addEvent([](Context& ctx) {
        // Your business logic - wrapped by all middleware
        return Result::Success();
    }, "BusinessLogic")
    
    .build();
```

**Middleware executes in LIFO (Last-In-First-Out) order:**
- Timer wraps Logger
- Logger wraps BusinessLogic
- Execution: Timer → Logger → BusinessLogic → Logger → Timer

### 4. Fault Tolerance

Control how the chain handles failures:

```cpp
// STRICT: Stop on first error (default)
auto chain = ChainBuilder(FaultToleranceMode::Strict)
    .addEvent(/* ... */)
    .build();

// LENIENT: Continue execution, log failures
auto chain = ChainBuilder(FaultToleranceMode::Lenient)
    .addEvent(/* ... */)
    .build();

// BEST_EFFORT: Ignore all errors
auto chain = ChainBuilder(FaultToleranceMode::BestEffort)
    .addEvent(/* ... */)
    .build();

// CUSTOM: Use custom failure handler
auto chain = ChainBuilder(FaultToleranceMode::Custom)
    .setFailureHandler([](Chain& chain, Event& event, const Result& result) {
        std::cout << "Event " << event.name() << " failed\n";
        return true; // continue execution
    })
    .addEvent(/* ... */)
    .build();
```

## Advanced Examples

### Complex Data Types

```cpp
struct Order {
    int id;
    double amount;
    std::string customer;
    bool validated = false;
};

auto chain = ChainBuilder()
    .addEvent([](Context& ctx) {
        Order order{123, 99.99, "alice@example.com"};
        ctx.set("order", order);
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
        return Result::Success();
    }, "ValidateOrder")
    
    .build();

auto result = chain->execute();
```

### Shared Resources

```cpp
// Create shared resource
auto database = std::make_shared<Database>();

auto chain = ChainBuilder()
    .addEvent([database](Context& ctx) {
        // Lambda captures shared_ptr, keeping database alive
        ctx.setShared("db", database);
        return Result::Success();
    }, "Setup")
    
    .addEvent([](Context& ctx) {
        if (auto db = ctx.getShared<Database>("db")) {
            db->insert("key", "value");
        }
        return Result::Success();
    }, "Insert")
    
    .build();

chain->execute();

// database is still accessible after chain execution
```

### Error Handling

```cpp
try {
    auto chain = ChainBuilder()
        .addEvent([](Context& ctx) {
            // This might throw
            if (someCondition) {
                return Result::Failure(ErrorCode::InvalidParameter, "Bad input");
            }
            return Result::Success();
        }, "ValidateInput")
        .build();
    
    auto result = chain->execute();
    
    if (!result) {
        std::cout << "Chain failed with " << result.failures.size() << " errors:\n";
        for (const auto& failure : result.failures) {
            std::cout << "  - " << failure.event_name << ": " 
                      << failure.error_message << "\n";
        }
    }
    
} catch (const EventChainException& e) {
    std::cerr << "EventChain error: " << e.what() << "\n";
    std::cerr << "Error code: " << static_cast<int>(e.code()) << "\n";
}
```

## API Reference

### Context

| Method | Description |
|--------|-------------|
| `set<T>(key, value)` | Store a value with type `T` |
| `setShared<T>(key, shared_ptr)` | Store a shared pointer |
| `get<T>(key)` | Retrieve value as `std::optional<T>` |
| `getShared<T>(key)` | Retrieve as `std::shared_ptr<T>` |
| `has(key)` | Check if key exists |
| `remove(key)` | Remove a key |
| `clear()` | Remove all entries |
| `count()` | Get number of entries |
| `memoryUsage()` | Get estimated memory usage |

### Event

```cpp
Event(ExecuteFunc func, std::string name = "UnnamedEvent")
```

- `func`: Lambda or function taking `Context&` and returning `Result`
- `name`: Optional event name for debugging

### Middleware

```cpp
Middleware(ExecuteFunc func, std::string name = "UnnamedMiddleware")
```

- `func`: Lambda taking `(Result&, Event&, Context&, NextFunc)` and returning `void`
- `name`: Optional middleware name

### ChainBuilder

| Method | Description |
|--------|-------------|
| `addEvent(unique_ptr<Event>)` | Add an event |
| `addEvent(lambda, name)` | Add event from lambda |
| `useMiddleware(unique_ptr<Middleware>)` | Add middleware |
| `useMiddleware(lambda, name)` | Add middleware from lambda |
| `setFailureHandler(handler)` | Set custom failure handler |
| `build()` | Build and return the chain |

### Result

```cpp
struct Result {
    bool success;
    ErrorCode error_code;
    std::string error_message;
    
    static Result Success();
    static Result Failure(ErrorCode code, std::string message);
    explicit operator bool() const; // Check success
};
```

### ChainResult

```cpp
struct ChainResult {
    bool success;
    std::vector<FailureInfo> failures;
    
    explicit operator bool() const; // Check success
};
```

## Design Principles

### 1. RAII and Automatic Cleanup

All resources are managed automatically:

```cpp
{
    auto chain = ChainBuilder()
        .addEvent(/* ... */)
        .build();
    
    chain->execute();
    
} // Chain, events, middleware automatically cleaned up
```

### 2. Move Semantics for Performance

```cpp
auto event = std::make_unique<Event>(/* ... */);
chain->addEvent(std::move(event)); // Ownership transferred, no copies
```

### 3. Type Safety with Templates

```cpp
ctx.set("value", 42);          // Stored as int
auto v = ctx.get<int>("value"); // Type-safe retrieval
// ctx.get<std::string>("value") would return nullopt
```

### 4. Exception Safety

All operations provide strong exception guarantees. If an exception occurs:
- No partial modifications
- Resources are cleaned up automatically
- State remains valid

## Comparison with C Version

| Feature | C Version | C++ Version |
|---------|-----------|-------------|
| Memory Management | Manual (`malloc`/`free`) | Automatic (smart pointers) |
| Type Safety | `void*` with casts | Templates with `std::any` |
| Error Handling | Error codes | Exceptions + Result types |
| Reference Counting | Manual implementation | `std::shared_ptr` |
| Collections | Manual arrays | `std::vector`, `std::unordered_map` |
| Threading | Platform-specific | `std::mutex`, `std::atomic` |
| Function Pointers | Raw pointers | `std::function` with lambdas |
| API Style | Procedural | Object-oriented + Functional |

## Performance

The C++ version maintains the same performance characteristics as the C version:

- **Zero-cost abstractions** - Modern C++ features compile to equivalent assembly
- **Inline optimizations** - Header-only design enables aggressive inlining
- **Move semantics** - Eliminates unnecessary copies
- **Smart pointer overhead** - Minimal (atomic ref count increment/decrement)
- **Template instantiation** - Happens at compile time, no runtime cost

## Requirements

- **C++17 or later**
- **Threading library** (`-pthread` on Unix-like systems)
- **No external dependencies** - Header-only, standard library only

## Building

### Direct Compilation

```bash
g++ -std=c++17 -pthread -O3 -o myapp myapp.cpp
```

### With CMake

```cmake
cmake_minimum_required(VERSION 3.15)
project(MyProject)

set(CMAKE_CXX_STANDARD 17)

add_executable(myapp myapp.cpp)
target_link_libraries(myapp pthread)
```

### Cross-Platform

The library works on:
- **Linux** (GCC, Clang)
- **macOS** (Clang, Apple Clang)
- **Windows** (MSVC, MinGW)
- **BSD** (Clang, GCC)

## Thread Safety

- `Context` is thread-safe (uses internal mutex)
- `Chain` execution is protected against reentrancy
- Multiple chains can execute concurrently
- Middleware can safely access shared resources with proper synchronization

## Examples

See `examples.cpp` for comprehensive examples including:

1. Basic chain with lambdas
2. Type-safe context with complex types
3. Middleware pipeline
4. Error handling with different fault tolerance modes
5. Custom failure handlers
6. Real-world order processing pipeline
7. Shared resource management

## License

MIT License

## Contributing

Contributions welcome! This is part of the EventChains project demonstrating the pattern's universality across programming languages.