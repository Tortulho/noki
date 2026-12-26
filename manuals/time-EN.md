# `time` Library — User Guide

The `time` library lets you create and manipulate points in time in Noki. Each object internally stores an absolute timestamp represented in **nanoseconds since the Unix Epoch** (`1970-01-01 00:00:00 UTC`).

The library distinguishes between two families of operations:

- **Absolute** (`getms`, `setms`, `getsec`, `setsec`, etc.): operate on the total elapsed time since the Unix Epoch.
- **Relative** (`getRelativems`, `setRelativems`, etc.): operate only on one component of the local date/time, preserving the remaining components.

Calendar components (`year`, `month`, `day`, `hour`, `min`, `sec`) are displayed in the local time zone of the machine running Noki.

## 1. Importing the library

```noki
import time
```

## 2. Creating time objects

### Current time

`time.now()` creates an object containing the system's current date and time.

```noki
import time

current = time.now()
say(current.formatted())
```

### Creating from calendar components

The eight-argument form accepts, in this order:

`year, month, day, hour, minute, second, millisecond, nanosecond`

The last argument represents the remaining nanoseconds after the milliseconds, in the range `0` to `999999`.

```noki
birthday = time.create(2000, 5, 20, 14, 30, 0, 125, 500)
say(birthday.formatted())
```

You can also provide the eight components in a vector:

```noki
birthday = time.create([2000, 5, 20, 14, 30, 0, 125, 500])
```

### Creating from a timestamp

A single integer argument is interpreted as an absolute timestamp in **nanoseconds**. A `float` argument is interpreted as seconds since the Unix Epoch.

```noki
from_ns = time.create(1000000000)   # 1 second after the Unix Epoch
from_sec = time.create(1.5)         # 1.5 seconds after the Unix Epoch
```

Without arguments, `time.create()` creates the zero point of the Unix Epoch. You can also create a copy from another time object:

```noki
copy = time.create(current)
```

`time.set(...)` is available as an alias for `time.create(...)` in the library interface. On time objects, `object.set(...)` is a mutating method that replaces that object's timestamp.

## 3. Absolute getters — totals since the Unix Epoch

These methods return the total amount of the specified unit since `1970-01-01 00:00:00 UTC`. **They do not return the component displayed on the clock.**

| Method | Return type | Meaning |
|---|---|---|
| `getns()` | `int` | Total nanoseconds since the Unix Epoch |
| `getms()` | `int` | Total milliseconds since the Unix Epoch |
| `getsec()` | `int` | Total seconds since the Unix Epoch |
| `getsec_float()` | `float` | Total seconds, including the fractional part |
| `getmin()` | `int` | Total minutes since the Unix Epoch |
| `getmin_float()` | `float` | Total minutes, including the fractional part |

Example:

```noki
instant = time.now()

say(instant.getns())
say(instant.getms())
say(instant.getsec())
say(instant.getsec_float())
say(instant.getmin())
say(instant.getmin_float())
```

The integer versions return the number of complete units. The `_float` versions preserve the fractional part.

### Absolute setters

Absolute setters replace the entire timestamp. They do not change only the corresponding clock field.

| Method | Argument | Meaning |
|---|---|---|
| `setns(value)` | `int` | Sets the timestamp to a total number of nanoseconds |
| `setms(value)` | `int` | Sets the timestamp to a total number of milliseconds |
| `setsec(value)` | `int` | Sets the timestamp to a total number of seconds |
| `setsec_float(value)` | `int` or `float` | Sets the timestamp in seconds, including a fraction |
| `setmin(value)` | `int` | Sets the timestamp to a total number of minutes |
| `setmin_float(value)` | `int` or `float` | Sets the timestamp in minutes, including a fraction |

```noki
instant = time.now()

instant.setms(1000)          # timestamp becomes 1 second after the Unix Epoch
instant.setsec(60)           # timestamp becomes 60 seconds after the Unix Epoch
instant.setsec_float(60.25)  # timestamp becomes 60.25 seconds after the Unix Epoch
instant.setmin(2)            # timestamp becomes 2 minutes after the Unix Epoch
instant.setmin_float(2.5)    # timestamp becomes 2.5 minutes after the Unix Epoch
```

The general `set(...)` method accepts the same forms as object creation: an integer timestamp in nanoseconds, seconds as a `float`, another `time` object, a vector of eight components, or eight separately supplied components.

```noki
instant.set(5000000000)
instant.set(2026, 12, 26, 12, 0, 0, 0, 0)
```

## 4. Relative getters — local date/time components

Relative getters return only the current component of the time object.

| Method | Return type | Range / meaning |
|---|---|---|
| `getRelativeyear()` | `int` | Year, e.g. `2026` |
| `getRelativemonth()` | `int` | Month, from `1` to `12` |
| `getRelativeday()` | `int` | Day of the month |
| `getRelativehour()` | `int` | Hour, from `0` to `23` |
| `getRelativemin()` | `int` | Minute, from `0` to `59` |
| `getRelativesec()` | `int` | Second, from `0` to `59` |
| `getRelativems()` | `int` | Millisecond, from `0` to `999` |
| `getRelativens()` | `int` | Remaining nanoseconds within the millisecond, from `0` to `999999` |

Example:

```noki
instant = time.now()

say(instant.getRelativeyear())
say(instant.getRelativemonth())
say(instant.getRelativeday())
say(instant.getRelativehour())
say(instant.getRelativemin())
say(instant.getRelativesec())
say(instant.getRelativems())
say(instant.getRelativens())
```

For compatibility, `getyear()`, `getmonth()`, `getday()` and `gethour()` are also available. These return calendar/clock components, not totals since the Unix Epoch. `gethour()` is equivalent to `getRelativehour()`.

### Relative setters

Relative setters replace only the specified component and preserve the other components of the timestamp.

| Method | Accepted range |
|---|---|
| `setRelativeyear(value)` | Year supported by the platform |
| `setRelativemonth(value)` | `1` to `12` |
| `setRelativeday(value)` | `1` to `31`, provided the date exists |
| `setRelativehour(value)` | `0` to `23` |
| `setRelativemin(value)` | `0` to `59` |
| `setRelativesec(value)` | `0` to `59` |
| `setRelativems(value)` | `0` to `999` |
| `setRelativens(value)` | `0` to `999999` |

```noki
instant = time.now()

instant.setRelativehour(8)
instant.setRelativemin(30)
instant.setRelativesec(0)
instant.setRelativems(250)
instant.setRelativens(500)
```

When changing the month or year, if the current day does not exist in the target month/year, the day is adjusted to the last valid day. For example, changing January 31 to February adjusts the day to 28 or 29. `setRelativeday()` requires the resulting date to be valid.

`setRelativems()` preserves the remaining nanoseconds within the millisecond. `setRelativens()` preserves the millisecond and replaces only the remaining nanoseconds.

## 5. Formatted representation

`formatted()` returns a vector containing eight integers:

```text
[year, month, day, hour, minute, second, millisecond, remaining_nanoseconds]
```

Example:

```noki
instant = time.now()
parts = instant.formatted()
say(parts)
```

The old name `formated()` (with one `t`) is also registered as an alias for `formatted()`.

## 6. Adding time

The `add...` methods increment the object's current timestamp instead of replacing it.

| Method | Behaviour |
|---|---|
| `addns(value)` | Adds nanoseconds |
| `addms(value)` | Adds milliseconds |
| `addsec(value)` | Adds seconds |
| `addmin(value)` | Adds minutes |
| `addhour(value)` | Adds hours (a duration of 60 minutes) |
| `addday(value)` | Adds days (24-hour durations) |
| `addmonth(value)` | Adds calendar months |
| `addyear(value)` | Adds calendar years |

```noki
instant = time.now()

instant.addsec(30)
instant.addmin(5)
instant.addhour(1)
instant.addday(2)
instant.addmonth(1)
instant.addyear(1)
```

`addns`, `addms`, `addsec`, `addmin`, `addhour` and `addday` represent fixed durations. In particular, `addday(1)` adds exactly 24 hours. `addmonth` and `addyear` operate on the local calendar; if the day does not exist in the target month, it is adjusted to the last day of that month.

## 7. Getting current clock components without creating an object

The library provides static functions that query the system's current time directly:

```noki
say(time.getrealtimeyear())
say(time.getrealtimemonth())
say(time.getrealtimeday())
say(time.getrealtimehour())
say(time.getrealtimemin())
say(time.getrealtimesec())
```

These functions take no arguments and return components of the current local calendar/clock time.

## 8. Complete example

```noki
import time

# Create an object using the current time.
start = time.now()

say("Timestamp in milliseconds:")
say(start.getms())

say("Timestamp in seconds:")
say(start.getsec())
say(start.getsec_float())

say("Local components:")
say(start.getRelativehour())
say(start.getRelativemin())
say(start.getRelativesec())

# Change only the hour and minute, without changing the date.
start.setRelativehour(9)
start.setRelativemin(45)

# Advance by 90 seconds.
start.addsec(90)

# Get the vector representation.
say(start.formatted())

# Create another object from the absolute timestamp in nanoseconds.
copy = time.create(start.getns())
say(copy.formatted())
```

## 9. Compatibility with previous names

To make migration from older code easier, the following aliases remain registered on `time` objects:

- `setin_ns` is equivalent to replacing the nanosecond fraction of the current second (`0` to `999999999`).
- `setin_ms`, `setin_sec`, `setin_min`, `setin_hour`, `setin_day` and `setin_month` correspond to the respective relative setters.
- `addin_ns`, `addin_ms`, `addin_sec`, `addin_min`, `addin_hour`, `addin_day`, `addin_month` and `addin_year` correspond to the respective `add...` methods.

For new code, using the `setRelative...` and `add...` names is recommended.

## 10. Important notes

1. Absolute timestamps are stored in nanoseconds since the Unix Epoch. Therefore, `time.create(integer)` interprets the integer as **nanoseconds**, not seconds or milliseconds.
2. `time.create(float)` interprets the value as **seconds** since the Unix Epoch.
3. Calendar components and dates are converted using the system's local time zone.
4. Absolute setters replace the entire timestamp; relative setters change only the specified component.
5. Mutating methods accept integer values, except `setsec_float()` and `setmin_float()`, which accept integers or `float` values.
6. Calendar values and dates are validated. A value outside the permitted range produces a runtime error.
