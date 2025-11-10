/**
 * ==============================================================================
 * EventChains - High-Performance Event Processing Library
 * C++ Implementation
 * ==============================================================================
 * Version: 3.1.0
 *
 * Modern C++ implementation of the EventChains library using RAII, smart
 * pointers, templates, and move semantics.
 *
 * Copyright (c) 2024 EventChains Project
 * Licensed under the MIT License
 * ==============================================================================
 */

#ifndef EVENTCHAINS_HPP
#define EVENTCHAINS_HPP

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <functional>
#include <stdexcept>
#include <atomic>
#include <mutex>
#include <optional>
#include <type_traits>
#include <any>

namespace EventChains {

/* ==============================================================================
 * Version Information
 * ==============================================================================
 */

constexpr int VERSION_MAJOR = 3;
constexpr int VERSION_MINOR = 1;
constexpr int VERSION_PATCH = 0;
constexpr const char* VERSION_STRING = "3.1.0";

/* ==============================================================================
 * Configuration Constants
 * ==============================================================================
 */

constexpr size_t MAX_EVENTS = 1024;
constexpr size_t MAX_MIDDLEWARE = 16;
constexpr size_t MAX_CONTEXT_ENTRIES = 512;
constexpr size_t MAX_CONTEXT_MEMORY = 10485760; // 10 MB

/* ==============================================================================
 * Error Codes
 * ==============================================================================
 */

enum class ErrorCode {
    Success = 0,
    NullPointer,
    InvalidParameter,
    OutOfMemory,
    CapacityExceeded,
    KeyTooLong,
    NameTooLong,
    NotFound,
    Overflow,
    EventExecutionFailed,
    MiddlewareFailed,
    Reentrancy,
    MemoryLimitExceeded,
    InvalidFunctionPointer,
    TimeConversion,
    SignalInterrupted
};

/* ==============================================================================
 * Fault Tolerance Modes
 * ==============================================================================
 */

enum class FaultToleranceMode {
    Strict,      // Stop on first error
    Lenient,     // Log errors but continue
    BestEffort,  // Ignore all errors
    Custom       // Use custom failure handler
};

/* ==============================================================================
 * Error Detail Levels
 * ==============================================================================
 */

enum class ErrorDetailLevel {
    Full,
    Minimal
};

/* ==============================================================================
 * Exception Types
 * ==============================================================================
 */

class EventChainException : public std::runtime_error {
public:
    EventChainException(ErrorCode code, const std::string& message)
        : std::runtime_error(message), error_code_(code) {}

    ErrorCode code() const noexcept { return error_code_; }

private:
    ErrorCode error_code_;
};

/* ==============================================================================
 * Forward Declarations
 * ==============================================================================
 */

class Context;
class Event;
class Middleware;
class Chain;

/* ==============================================================================
 * Result Types
 * ==============================================================================
 */

struct Result {
    bool success = true;
    ErrorCode error_code = ErrorCode::Success;
    std::string error_message;

    Result() = default;

    static Result Success() {
        return Result{};
    }

    static Result Failure(ErrorCode code, const std::string& message = "") {
        Result r;
        r.success = false;
        r.error_code = code;
        r.error_message = message;
        return r;
    }

    explicit operator bool() const noexcept {
        return success;
    }
};

struct FailureInfo {
    std::string event_name;
    std::string error_message;
    ErrorCode error_code;
};

struct ChainResult {
    bool success = true;
    std::vector<FailureInfo> failures;

    explicit operator bool() const noexcept {
        return success;
    }
};

/* ==============================================================================
 * Context - Thread-Safe Key-Value Storage
 * ==============================================================================
 */

class Context {
public:
    Context() = default;
    ~Context() = default;

    // Non-copyable but movable
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;
    Context(Context&&) noexcept = default;
    Context& operator=(Context&&) noexcept = default;

    /**
     * Set a value with type safety
     * Uses std::any for type erasure and std::shared_ptr for lifetime management
     */
    template<typename T>
    void set(const std::string& key, T&& value) {
        validateKey(key);

        std::lock_guard<std::mutex> lock(mutex_);

        // Wrap in shared_ptr and then in any for automatic cleanup
        auto ptr = std::make_shared<std::decay_t<T>>(std::forward<T>(value));
        entries_[key] = ptr;

        updateMemoryUsage();
        checkMemoryLimit();
    }

    /**
     * Set a shared pointer directly (for explicit shared ownership)
     */
    template<typename T>
    void setShared(const std::string& key, std::shared_ptr<T> value) {
        validateKey(key);

        std::lock_guard<std::mutex> lock(mutex_);
        entries_[key] = value;

        updateMemoryUsage();
        checkMemoryLimit();
    }

    /**
     * Get a value with type safety
     * Returns std::optional for safe access
     */
    template<typename T>
    std::optional<T> get(const std::string& key) const {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = entries_.find(key);
        if (it == entries_.end()) {
            return std::nullopt;
        }

        try {
            // Try to cast to shared_ptr<T>
            auto ptr = std::any_cast<std::shared_ptr<T>>(it->second);
            if (ptr) {
                return *ptr;
            }
        } catch (const std::bad_any_cast&) {
            // Type mismatch
        }

        return std::nullopt;
    }

    /**
     * Get a shared pointer to the value
     */
    template<typename T>
    std::shared_ptr<T> getShared(const std::string& key) const {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = entries_.find(key);
        if (it == entries_.end()) {
            return nullptr;
        }

        try {
            return std::any_cast<std::shared_ptr<T>>(it->second);
        } catch (const std::bad_any_cast&) {
            return nullptr;
        }
    }

    /**
     * Check if a key exists
     */
    bool has(const std::string& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.find(key) != entries_.end();
    }

    /**
     * Remove a key
     */
    bool remove(const std::string& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto removed = entries_.erase(key) > 0;
        if (removed) {
            updateMemoryUsage();
        }
        return removed;
    }

    /**
     * Clear all entries
     */
    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.clear();
        memory_usage_ = sizeof(Context);
    }

    /**
     * Get the number of entries
     */
    size_t count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }

    /**
     * Get memory usage estimate
     */
    size_t memoryUsage() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return memory_usage_;
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::any> entries_;
    size_t memory_usage_ = sizeof(Context);

    void validateKey(const std::string& key) const {
        if (key.empty()) {
            throw EventChainException(ErrorCode::InvalidParameter, "Key cannot be empty");
        }
        if (key.length() > 256) {
            throw EventChainException(ErrorCode::KeyTooLong, "Key exceeds maximum length");
        }
    }

    void updateMemoryUsage() {
        memory_usage_ = sizeof(Context);
        for (const auto& [key, value] : entries_) {
            memory_usage_ += key.length() + sizeof(std::any);
        }
    }

    void checkMemoryLimit() {
        if (memory_usage_ > MAX_CONTEXT_MEMORY) {
            throw EventChainException(ErrorCode::MemoryLimitExceeded,
                                     "Context memory limit exceeded");
        }
        if (entries_.size() > MAX_CONTEXT_ENTRIES) {
            throw EventChainException(ErrorCode::CapacityExceeded,
                                     "Context entry limit exceeded");
        }
    }
};

/* ==============================================================================
 * Event - Chainable Event
 * ==============================================================================
 */

class Event {
public:
    using ExecuteFunc = std::function<Result(Context&)>;

    Event(ExecuteFunc func, std::string name = "UnnamedEvent")
        : execute_(std::move(func)), name_(std::move(name)) {
        if (!execute_) {
            throw EventChainException(ErrorCode::InvalidFunctionPointer,
                                     "Event execute function cannot be null");
        }
    }

    virtual ~Event() = default;

    // Non-copyable but movable
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;
    Event(Event&&) noexcept = default;
    Event& operator=(Event&&) noexcept = default;

    Result execute(Context& context) {
        return execute_(context);
    }

    const std::string& name() const noexcept {
        return name_;
    }

    void setName(std::string name) {
        name_ = std::move(name);
    }

protected:
    ExecuteFunc execute_;
    std::string name_;
};

/* ==============================================================================
 * Middleware - Event Processing Middleware
 * ==============================================================================
 */

class Middleware {
public:
    using NextFunc = std::function<void(Result&, Event&, Context&)>;
    using ExecuteFunc = std::function<void(Result&, Event&, Context&, NextFunc)>;

    Middleware(ExecuteFunc func, std::string name = "UnnamedMiddleware")
        : execute_(std::move(func)), name_(std::move(name)) {
        if (!execute_) {
            throw EventChainException(ErrorCode::InvalidFunctionPointer,
                                     "Middleware execute function cannot be null");
        }
    }

    virtual ~Middleware() = default;

    // Non-copyable but movable
    Middleware(const Middleware&) = delete;
    Middleware& operator=(const Middleware&) = delete;
    Middleware(Middleware&&) noexcept = default;
    Middleware& operator=(Middleware&&) noexcept = default;

    void execute(Result& result, Event& event, Context& context, NextFunc next) {
        execute_(result, event, context, std::move(next));
    }

    const std::string& name() const noexcept {
        return name_;
    }

protected:
    ExecuteFunc execute_;
    std::string name_;
};

/* ==============================================================================
 * Chain - Event Chain with Middleware Pipeline
 * ==============================================================================
 */

class Chain {
public:
    using FailureHandler = std::function<bool(Chain&, Event&, const Result&)>;

    explicit Chain(FaultToleranceMode mode = FaultToleranceMode::Strict,
                   ErrorDetailLevel detail_level = ErrorDetailLevel::Full)
        : fault_tolerance_(mode)
        , error_detail_level_(detail_level)
        , is_executing_(false)
        , signal_interrupted_(false) {}

    ~Chain() = default;

    // Non-copyable but movable
    Chain(const Chain&) = delete;
    Chain& operator=(const Chain&) = delete;
    Chain(Chain&&) noexcept = default;
    Chain& operator=(Chain&&) noexcept = default;

    /**
     * Add an event to the chain
     */
    Chain& addEvent(std::unique_ptr<Event> event) {
        if (!event) {
            throw EventChainException(ErrorCode::NullPointer, "Event cannot be null");
        }

        if (is_executing_.load()) {
            throw EventChainException(ErrorCode::Reentrancy,
                                     "Cannot modify chain during execution");
        }

        if (events_.size() >= MAX_EVENTS) {
            throw EventChainException(ErrorCode::CapacityExceeded,
                                     "Maximum event count exceeded");
        }

        events_.push_back(std::move(event));
        return *this;
    }

    /**
     * Add middleware to the chain
     */
    Chain& useMiddleware(std::unique_ptr<Middleware> middleware) {
        if (!middleware) {
            throw EventChainException(ErrorCode::NullPointer, "Middleware cannot be null");
        }

        if (is_executing_.load()) {
            throw EventChainException(ErrorCode::Reentrancy,
                                     "Cannot modify chain during execution");
        }

        if (middlewares_.size() >= MAX_MIDDLEWARE) {
            throw EventChainException(ErrorCode::CapacityExceeded,
                                     "Maximum middleware count exceeded");
        }

        middlewares_.push_back(std::move(middleware));
        return *this;
    }

    /**
     * Set custom failure handler
     */
    void setFailureHandler(FailureHandler handler) {
        failure_handler_ = std::move(handler);
    }

    /**
     * Get the context
     */
    Context& context() noexcept {
        return context_;
    }

    const Context& context() const noexcept {
        return context_;
    }

    /**
     * Execute the chain
     */
    ChainResult execute() {
        // Check for reentrancy
        bool expected = false;
        if (!is_executing_.compare_exchange_strong(expected, true)) {
            throw EventChainException(ErrorCode::Reentrancy,
                                     "Chain is already executing");
        }

        // RAII guard to clear executing flag
        struct ExecutionGuard {
            std::atomic<bool>& flag;
            ~ExecutionGuard() { flag.store(false); }
        } guard{is_executing_};

        ChainResult chain_result;
        chain_result.success = true;

        // Execute each event
        for (auto& event : events_) {
            Result event_result;

            // Execute with middleware pipeline
            executeEventWithMiddleware(*event, event_result);

            if (!event_result.success) {
                bool should_continue = handleFailure(*event, event_result, chain_result);

                if (!should_continue) {
                    chain_result.success = false;
                    break;
                }
            }
        }

        // Update success based on failures
        if (!chain_result.failures.empty() &&
            fault_tolerance_ == FaultToleranceMode::Strict) {
            chain_result.success = false;
        }

        return chain_result;
    }

    /**
     * Check if interrupted by signal
     */
    bool wasInterrupted() const noexcept {
        return signal_interrupted_.load();
    }

    /**
     * Get fault tolerance mode
     */
    FaultToleranceMode faultTolerance() const noexcept {
        return fault_tolerance_;
    }

    /**
     * Get error detail level
     */
    ErrorDetailLevel errorDetailLevel() const noexcept {
        return error_detail_level_;
    }

private:
    std::vector<std::unique_ptr<Event>> events_;
    std::vector<std::unique_ptr<Middleware>> middlewares_;
    Context context_;
    FaultToleranceMode fault_tolerance_;
    ErrorDetailLevel error_detail_level_;
    FailureHandler failure_handler_;
    std::atomic<bool> is_executing_;
    std::atomic<bool> signal_interrupted_;

    void executeEventWithMiddleware(Event& event, Result& result) {
        if (middlewares_.empty()) {
            // No middleware, execute directly
            result = event.execute(context_);
        } else {
            // Build middleware pipeline
            executeMiddlewareChain(0, result, event);
        }
    }

    void executeMiddlewareChain(size_t index, Result& result, Event& event) {
        if (index >= middlewares_.size()) {
            // End of middleware chain, execute event
            result = event.execute(context_);
            return;
        }

        // Create next function for this middleware
        auto next = [this, index, &event](Result& r, Event& e, Context& ctx) {
            executeMiddlewareChain(index + 1, r, e);
        };

        // Execute current middleware
        middlewares_[index]->execute(result, event, context_, next);
    }

    bool handleFailure(Event& event, const Result& event_result, ChainResult& chain_result) {
        // Record failure
        FailureInfo failure;
        failure.event_name = event.name();
        failure.error_message = event_result.error_message;
        failure.error_code = event_result.error_code;
        chain_result.failures.push_back(std::move(failure));

        // Determine if we should continue
        switch (fault_tolerance_) {
            case FaultToleranceMode::Strict:
                return false;

            case FaultToleranceMode::Lenient:
            case FaultToleranceMode::BestEffort:
                return true;

            case FaultToleranceMode::Custom:
                if (failure_handler_) {
                    return failure_handler_(*this, event, event_result);
                }
                return false;
        }

        return false;
    }
};

/* ==============================================================================
 * Utility Functions
 * ==============================================================================
 */

inline const char* errorCodeToString(ErrorCode code) {
    switch (code) {
        case ErrorCode::Success: return "Success";
        case ErrorCode::NullPointer: return "NULL pointer";
        case ErrorCode::InvalidParameter: return "Invalid parameter";
        case ErrorCode::OutOfMemory: return "Out of memory";
        case ErrorCode::CapacityExceeded: return "Capacity exceeded";
        case ErrorCode::KeyTooLong: return "Key too long";
        case ErrorCode::NameTooLong: return "Name too long";
        case ErrorCode::NotFound: return "Not found";
        case ErrorCode::Overflow: return "Arithmetic overflow";
        case ErrorCode::EventExecutionFailed: return "Event execution failed";
        case ErrorCode::MiddlewareFailed: return "Middleware failed";
        case ErrorCode::Reentrancy: return "Reentrancy detected";
        case ErrorCode::MemoryLimitExceeded: return "Memory limit exceeded";
        case ErrorCode::InvalidFunctionPointer: return "Invalid function pointer";
        case ErrorCode::TimeConversion: return "Time conversion error";
        case ErrorCode::SignalInterrupted: return "Signal interrupted";
        default: return "Unknown error";
    }
}

inline std::string versionString() {
    return VERSION_STRING;
}

inline std::tuple<int, int, int> versionNumbers() {
    return {VERSION_MAJOR, VERSION_MINOR, VERSION_PATCH};
}

/* ==============================================================================
 * Builder Pattern for Convenient Chain Construction
 * ==============================================================================
 */

class ChainBuilder {
public:
    explicit ChainBuilder(FaultToleranceMode mode = FaultToleranceMode::Strict)
        : chain_(std::make_unique<Chain>(mode)) {}

    ChainBuilder& addEvent(std::unique_ptr<Event> event) {
        chain_->addEvent(std::move(event));
        return *this;
    }

    template<typename Func>
    ChainBuilder& addEvent(Func&& func, std::string name = "UnnamedEvent") {
        auto event = std::make_unique<Event>(std::forward<Func>(func), std::move(name));
        chain_->addEvent(std::move(event));
        return *this;
    }

    ChainBuilder& useMiddleware(std::unique_ptr<Middleware> middleware) {
        chain_->useMiddleware(std::move(middleware));
        return *this;
    }

    template<typename Func>
    ChainBuilder& useMiddleware(Func&& func, std::string name = "UnnamedMiddleware") {
        auto middleware = std::make_unique<Middleware>(std::forward<Func>(func), std::move(name));
        chain_->useMiddleware(std::move(middleware));
        return *this;
    }

    ChainBuilder& setFailureHandler(Chain::FailureHandler handler) {
        chain_->setFailureHandler(std::move(handler));
        return *this;
    }

    std::unique_ptr<Chain> build() {
        return std::move(chain_);
    }

private:
    std::unique_ptr<Chain> chain_;
};

} // namespace EventChains

#endif // EVENTCHAINS_HPP