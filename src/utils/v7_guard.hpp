// SPDX-License-Identifier: GPL-3.0
#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <mutex>
#include <stdexcept>
#include <string>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

namespace v7 {
using Clock = std::chrono::steady_clock;
inline int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count();
}

struct Watchdog {  // Access only under cmd_mutex_.
    using Command = std::array<float,3>;
    int64_t last = 0;
    bool neutral_required = false;
    static constexpr int64_t timeout_ns = 250000000;
    void reset(Command& cmd, bool require_neutral) {
        cmd = {};
        last = 0;
        neutral_required = require_neutral;
    }
    bool expire(Command& cmd, int64_t now) {
        if (!last || now - last < timeout_ns) return false;
        reset(cmd, true);
        return true;
    }
    void receive(Command& cmd, Command candidate, int64_t now) {
        expire(cmd, now);
        for (float x : candidate) {
            if (!std::isfinite(x)) return reset(cmd, true);
            if (neutral_required && x != 0) return;
        }
        neutral_required = false;
        last = now;
        cmd = candidate;
    }
};

// Discrete stopping distance: choose a step that leaves room to brake on subsequent ticks.
inline float limited(float desired, float prev, float& step, float max_delta) {
    const double error = double(desired) - prev;
    const double speed = std::min(std::abs(error),
        std::max(double(max_delta), 0.5 * (std::sqrt(double(max_delta)*max_delta + 8*max_delta*std::abs(error)) - max_delta)));
    step = std::clamp(float(std::copysign(speed, error)), step-max_delta, step+max_delta);
    return prev + step;
}

constexpr int axes = 32;
struct Record {
    int64_t stamp;
    double elapsed_ms;
    int32_t n, policy, frame, axis;
    double measured, lo, hi;
    char entry[96];
    float q[axes], dq[axes], effort[axes], target[axes], sent[axes];
    int64_t commit;
    template<class State> void feedback(const State& state) {
        std::copy_n(state.position.begin(), n, q);
        std::copy_n(state.velocity.begin(), n, dq);
        std::copy_n(state.effort.begin(), n, effort);
    }
};
static_assert(sizeof(Record)==800);
struct Event { int64_t stamp; char why[248]; };
struct Log {
    Record control[1250], inference[250];
    Event events[32];
};

// Linux shared file, single writer per lane. No file open, formatting or flushing on normal RT ticks.
// A partial final row is discarded by the offline reader.
class Recorder {
    Log* log = nullptr;
    int fd = -1;
    unsigned ci = 0, ii = 0;
    unsigned ei = 0;
    std::mutex event_mutex;
    static void put(Record& dst, const Record& src) {
        __atomic_store_n(&dst.commit, 0, __ATOMIC_SEQ_CST);
        std::memcpy(&dst, &src, offsetof(Record,commit));
        __atomic_store_n(&dst.commit, src.stamp, __ATOMIC_RELEASE);
    }
public:
    Recorder() = default;
    Recorder(const Recorder&) = delete;
    ~Recorder() { close_log(); }
private:
    void close_log() {
        if (!log) return;
        if (::msync(log, sizeof(Log), MS_SYNC)) std::perror("V7 msync");
        ::munmap(log, sizeof(Log));
        ::close(fd);
        log = nullptr;
    }
public:
    // Called only after both writers have stopped and the motors are deinitialized.
    void flush_stopped() {
        std::lock_guard<std::mutex> lock(event_mutex);
        if (log && ::msync(log, sizeof(Log), MS_SYNC)) std::perror("V7 msync");
    }
    void open_log(int n) {
        if (n < 1 || n > axes) throw std::runtime_error("Unsupported recorder joint count");
        std::lock_guard<std::mutex> lock(event_mutex);
        close_log();
        const char* dir = std::getenv("RPO_LOG_DIR");
        std::string path = std::string(dir ? dir : "/var/tmp") + "/rpo-v7-XXXXXX";
        fd = ::mkstemp(path.data());
        if (fd < 0) throw std::runtime_error("Cannot create V7 flight log");
        void* p = ::posix_fallocate(fd,0,sizeof(Log)) ? MAP_FAILED :
            ::mmap(nullptr,sizeof(Log),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
        if (p == MAP_FAILED) {
            ::close(fd);
            ::unlink(path.c_str());
            throw std::runtime_error("Cannot reserve V7 flight log");
        }
        log = new(p) Log{};
        ci = ii = ei = 0;
        std::fprintf(stderr,"V7 flight log: %s\n",path.c_str());
        log->events[ei++] = {now_ns(),"open"};
    }
    void event(const char* why) {
        std::lock_guard<std::mutex> lock(event_mutex);
        if (!log) return;
        auto& e = log->events[ei++%32];
        std::snprintf(e.why,sizeof(e.why),"%s",why);
        e.stamp = now_ns();
    }
    void control(const Record& r) { if(log) put(log->control[ci++%1250],r); }
    void inference(Record& r) {
        r.elapsed_ms = (now_ns()-r.stamp)*1e-6;
        if(log) put(log->inference[ii++%250],r);
    }
};
} // namespace v7
