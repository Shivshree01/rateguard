#pragma once
#include <chrono>
#include <cstdint>

namespace rg {

using TimeMs = int64_t;  // integer milliseconds: no floating-point surprises at boundaries

// Limiters treat negative timestamps as 0 (time starts at 0).
inline TimeMs sanitizeTime(TimeMs t) { return t < 0 ? 0 : t; }

// Abstract interface: anything that can tell the time.
class Clock {
public:
    virtual ~Clock() = default;
    virtual TimeMs now() const = 0;
};

// Real time, for live use.
class SystemClock : public Clock {
public:
    TimeMs now() const override {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
};

// Controllable time, for tests and simulation.
class FakeClock : public Clock {
    TimeMs t_ = 0;
public:
    TimeMs now() const override { return t_; }
    void advance(TimeMs ms) { t_ += ms; }
    void set(TimeMs ms) { t_ = ms; }
};

}  // namespace rg