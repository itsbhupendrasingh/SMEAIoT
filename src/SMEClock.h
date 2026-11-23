#pragma once

#include <Arduino.h>

// SMEClock: run your own functions on a timer, so loop() needs no millis()
// code.
//
//   SME.clock.every(1000, sendData);   // sendData() every second
//   SME.clock.after(5000, hello);      // hello() once, 5 s from now
//   SME.clock.pause(id); SME.clock.resume(id); SME.clock.stop(id);
//   void loop() { SME.run(); }         // SME.run() runs SME.clock
//
// Or your own: SMEClock timer; ... void loop() { SME.run(); timer.run(); }
//
// Name it anything but "clock": that name is already taken by the C library's
// clock() function, so "SMEClock clock;" does not compile.
//
// Timers keep their pace (no drift when run() is a little late). After a long
// block in loop() a timer runs once and goes on from there, never a burst to
// catch up. Fixed size, no memory is allocated; millis() rollover is safe.

#ifndef SME_CLOCK_MAX
  #define SME_CLOCK_MAX 16   // timers per SMEClock
#endif

typedef void (*SMEClockFn)();

class SMEClock {
public:
  // Run [fn] every [ms] milliseconds. Returns the timer's id (for stop()),
  // or -1 when [fn] is null, [ms] is 0 or all SME_CLOCK_MAX timers are in use.
  int every(unsigned long ms, SMEClockFn fn) { return add(ms, fn, false); }

  // Run [fn] once, [ms] milliseconds from now. Returns the id, or -1.
  int after(unsigned long ms, SMEClockFn fn) { return add(ms, fn, true); }
  int once(unsigned long ms, SMEClockFn fn) { return add(ms, fn, true); }   // same as after()

  // Stop timer [id] for good and free its slot. Stopping one that is already
  // stopped, or a bad id, is fine.
  void stop(int id) {
    if (id < 0 || id >= SME_CLOCK_MAX) return;
    _t[id].fn = nullptr;
    _t[id].paused = false;
  }

  // Hold timer [id], keeping the time it has left. It keeps its slot.
  void pause(int id) {
    if (id < 0 || id >= SME_CLOCK_MAX) return;
    Timer& t = _t[id];
    if (!t.fn || t.paused) return;
    const unsigned long gone = millis() - t.last;
    t.left = gone >= t.period ? 0 : t.period - gone;
    t.paused = true;
  }

  // Carry on from where timer [id] was paused: it fires when the time it had
  // left has passed, then (for every()) keeps its period.
  void resume(int id) {
    if (id < 0 || id >= SME_CLOCK_MAX) return;
    Timer& t = _t[id];
    if (!t.fn || !t.paused) return;
    t.last = millis() - (t.period - t.left);
    t.paused = false;
  }

  // Call this in loop(). Runs every timer that is due.
  void run() {
    for (int i = 0; i < SME_CLOCK_MAX; i++) {
      Timer& t = _t[i];
      if (!t.fn || t.paused) continue;
      const unsigned long now = millis();
      const unsigned long late = now - t.last;   // rollover safe
      if (late < t.period) continue;

      // Next time: one period on, or from now if it fell more than one
      // period behind (so a long block never turns into a burst).
      t.last = (late >= 2 * t.period) ? now : t.last + t.period;

      const SMEClockFn fn = t.fn;
      const uint16_t serial = t.serial;
      const bool once = t.once;
      fn();   // may stop this timer or start others
      if (once && _t[i].fn && _t[i].serial == serial) _t[i].fn = nullptr;
    }
  }

private:
  struct Timer {
    SMEClockFn    fn = nullptr;
    unsigned long period = 0;
    unsigned long last = 0;
    unsigned long left = 0;       // time left when paused
    uint16_t      serial = 0;
    bool          once = false;
    bool          paused = false;
  };

  int add(unsigned long ms, SMEClockFn fn, bool once) {
    if (!fn || ms == 0) return -1;
    for (int i = 0; i < SME_CLOCK_MAX; i++) {
      Timer& t = _t[i];
      if (t.fn) continue;
      t.period = ms;
      t.last = millis();
      t.once = once;
      t.paused = false;
      t.serial = ++_serial;
      t.fn = fn;
      return i;
    }
    return -1;
  }

  Timer    _t[SME_CLOCK_MAX];
  uint16_t _serial = 0;
};
