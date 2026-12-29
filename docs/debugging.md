# Debugging Notes

## Bug 1: Log timestamps went backwards

### Symptom

`etch.log` showed events out of time order, although the sensor reports every 500 ms:

```text
2026-12-29 18:22:24.635 | control | Alarm | PressureReady
2026-12-29 18:22:24.380 | control | Alarm | PressureReady
2026-12-29 18:22:25.610 | control | Alarm | Fault
2026-12-29 18:22:25.075 | control | Alarm | PressureReady
```

In a 17-line log, the time went backwards 4 times.
This matters because the log is used to find what happened just before an alarm.

### Investigation

1. **Threads writing out of order?** No. These lines all came from the control thread,
   and `Logger::log()` reads the clock and writes the line under the same mutex.
2. **Data race?** No sign of one. ThreadSanitizer reported nothing.
3. **Wrong time value?** Yes. The seconds were correct, but the milliseconds looked random.
   That pointed to the line that calculates the milliseconds.

### Root cause

The code converted the time to microseconds, then took `% 1000`:

```cpp
const auto ms = std::chrono::duration_cast<std::chrono::microseconds>(
    now.time_since_epoch()).count() % 1000;
```

This gives the last three digits of the microseconds, not the milliseconds.
For example, `24.123456` seconds was logged as `24.456` instead of `24.123`.

### Fix

Convert to milliseconds before taking `% 1000`:

```cpp
const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
    now.time_since_epoch()).count() % 1000;
```

Fixed in commit `8098bc8`.

### Prevention

The existing format test only checked for three digits, so it accepted the wrong value.
I added `LoggerTest.TimestampsNeverGoBackwards`, which writes 20 lines 5 ms apart and
checks that the timestamps never decrease.

I ran the new test 50 times against each version: it failed every time with the old code
and passed every time with the fix.

**Lesson:** a correct format does not mean a correct value. Tests should check both.