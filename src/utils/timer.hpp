#pragma once

/**
 * @file timer.hpp
 * @brief Simple RAII timer utility for measuring execution time.
 *
 * Usage:
 *   {
 *       Timer t("My operation");
 *       // ... work ...
 *   }  // Prints elapsed time on destruction
 */

#include <chrono>
#include <string>
#include <iostream>

namespace chess {

class Timer {
public:
    explicit Timer(const std::string& label = "")
        : label_(label)
        , start_(std::chrono::steady_clock::now()) {}

    ~Timer() {
        if (!label_.empty()) {
            auto elapsed = elapsedMs();
            std::cout << label_ << ": " << elapsed << " ms" << std::endl;
        }
    }

    /** @brief Get elapsed time in milliseconds. */
    int64_t elapsedMs() const {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            now - start_).count();
    }

    /** @brief Reset the timer. */
    void reset() {
        start_ = std::chrono::steady_clock::now();
    }

private:
    std::string label_;
    std::chrono::steady_clock::time_point start_;
};

} // namespace chess
