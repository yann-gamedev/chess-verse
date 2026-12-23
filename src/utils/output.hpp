#pragma once

/**
 * @file output.hpp
 * @brief Thread-safe line output.
 *
 * The search thread prints "info" and "bestmove" while the main thread answers
 * commands such as "isready". Whole lines go through one lock so that they
 * never interleave.
 */

#include <iostream>
#include <mutex>
#include <string>

namespace chess {

inline void printLine(const std::string& line) {
    static std::mutex mutex;
    std::lock_guard<std::mutex> lock(mutex);
    std::cout << line << std::endl;
}

} // namespace chess
