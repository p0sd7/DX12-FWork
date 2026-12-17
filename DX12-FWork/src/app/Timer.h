#pragma once
#include <chrono>

class Timer {
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous_ = Clock::now();
public:
    float Tick() {
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - previous_).count();
        previous_ = now;
        return dt;
    }
};
