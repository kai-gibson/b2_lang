#ifndef TIME_H
#define TIME_H

#include <chrono>

struct TimeSpan {
  using TimePoint = decltype(std::chrono::high_resolution_clock::now());
  TimePoint _start;
  TimePoint _end;

  TimeSpan() = default;
  TimeSpan(TimePoint _start, TimePoint _end) : _start(_start), _end(_end) {}

  auto now() -> TimePoint { return std::chrono::high_resolution_clock::now(); }

  void start() { _start = now(); }
  void end() { _end = now(); }

  auto duration() -> double {
    std::chrono::duration<double, std::milli> ms_double = _end - _start;
    return ms_double.count();
  }
};

#endif  // TIME_H
