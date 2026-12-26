# Noki — Array Library

**Language:** English  
**API source:** `nokilibs/libnoki/array.noki` and `nokilibs/libcpp/array/array.cpp` from `noki2.zip`

## 1. Overview

The `array` library provides a typed, dynamically sized container. Unlike a Noki `vector`, an `Array` stores elements of one declared type. Its size can change, but its element type remains fixed until `convertto()` is called.

Import the library with:

```noki
import array
```

The public Noki class is `Array`. Its implementation is backed by the native `array_native` library.

## 2. Supported element types

An `Array` must be created with one of these exact type names:

| Type name | Accepted elements |
|---|---|
| `int` | Noki integers |
| `float` | Noki floating-point values |
| `bool` | `true` or `false` |
| `string` | Strings |
| `vector` | Noki vectors; each complete vector is one Array element |
| `array` | Other `Array` instances |
| `object` | Non-null Noki runtime objects |

The type name is case-sensitive. For example, use `Array("int")`, not `Array("Integer")`.

The element type is strict. An `Array("int")` cannot accept a `float`, and an `Array("float")` cannot accept an `int` unless the Array is converted first. The library does not automatically promote values when inserting or modifying elements.

`vector` elements may themselves contain mixed types, because each vector is stored as one element. The restrictions for sorting an `Array<vector>` are described in [Sorting](#11-sorting).

## 3. Creating an Array

### Empty Array

Use the `Array` constructor or the `create()` helper:

```noki
import array

numbers = Array("int")
words = create("string")
```

### Array with initial values

Pass a Noki vector as the second constructor argument, or use `createFrom()`:

```noki
numbers = Array("int", [10, 20, 30])
words = createFrom("string", ["red", "green", "blue"])
```

The initial vector must contain values compatible with the declared Array type. Every element is checked; incompatible values cause a runtime error.

### Construction reference

| Expression | Result |
|---|---|
| `Array(type)` | Creates an empty Array |
| `Array(type, values)` | Creates an Array and initializes it from a vector |
| `create(type)` | Helper that creates an empty Array |
| `createFrom(type, values)` | Helper that creates an initialized Array |

`type` must be one of the seven names listed above. `values` must be a Noki vector.

## 4. Basic information and access

### `getType()`

Returns the element type name as a string.

```noki
numbers = Array("int", [10, 20, 30])
println(numbers.getType())
```

Output:

```text
int
```

### `size()`

Returns the number of elements.

```noki
println(numbers.size())
```

### `empty()`

Returns `true` when the Array contains no elements; otherwise returns `false`.

### `get(position)`

Returns the element at the specified position without removing it.

```noki
numbers = Array("int", [10, 20, 30])
println(numbers.get(1))
println(numbers.get(-1))
```

Output:

```text
20
30
```

### Negative indices

Element positions support negative indices, counted from the end:

| Index | Meaning |
|---:|---|
| `0` | First element |
| `1` | Second element |
| `-1` | Last element |
| `-2` | Second-to-last element |
| `-size()` | First element |

An index outside the valid range raises a runtime error.

**Display note:** in the current Runtime, printing an `Array` object directly displays `<object>` rather than its contents. To inspect its values, retrieve them with `get()` and print them individually.

## 5. Modifying elements

### `modify(position, value)`

Replaces the element at `position`. The new value must match the Array's declared element type.

```noki
numbers = Array("int", [10, 20, 30])
numbers.modify(1, 99)

println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
```

Output:

```text
10
99
30
```

`modify()` changes the Array and returns `null`.

## 6. Adding elements

### `append(value)`

Adds one element to the end of the Array.

```noki
numbers = Array("int", [1, 2])
numbers.append(3)
```

### `add(value)`

Alias of `append()`. It also adds exactly one element to the end.

```noki
numbers.add(4)
```

### Adding an Array as one element

For an `Array("array")`, `append(Array)` and `add(Array)` add the supplied Array as a single nested element. They do not merge its contents into the receiving Array.

### `extend(other)`

Adds every element from another Array or from a Noki vector.

```noki
numbers = Array("int", [1, 2])
numbers.extend([3, 4])

moreNumbers = Array("int", [5, 6])
numbers.extend(moreNumbers)

println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
println(numbers.get(4))
println(numbers.get(5))
```

Output:

```text
1
2
3
4
5
6
```

When the source is another Array, both Arrays must have the same element type. When the source is a vector, every value in that vector must match the receiving Array's element type.

`append()`, `add()` and `extend()` modify the receiving Array and return `null`.

## 7. Searching for elements

### `find(value)`

Returns the index of the first matching element. Returns `-1` when no match is found.

```noki
numbers = Array("int", [10, 20, 30, 20])

println(numbers.find(20))
println(numbers.find(99))
```

Output:

```text
1
-1
```

### Search from a starting position

`find(value, from_position)` searches from the specified position to the end of the Array.

```noki
numbers = Array("int", [10, 20, 30, 20])
println(numbers.find(20, 2))
```

Output:

```text
3
```

### Search within a range

A range is half-open: `[from, until)`. The first position is included and `until` is excluded. After normalization, both endpoints must be within the Array bounds; `size()` is a valid exclusive end position. Negative endpoints are interpreted relative to the end of the Array.

The range can be passed as a vector containing exactly two integers:

```noki
numbers = Array("int", [10, 20, 30, 20, 40])
println(numbers.find(20, [2, 5]))
```

Or as two integer arguments:

```noki
println(numbers.find(20, 2, 5))
```

Both examples search positions `2`, `3` and `4`.

### `count(value)`

Returns the total number of occurrences of `value` in the entire Array.

```noki
numbers = Array("int", [10, 20, 30, 20])
println(numbers.count(20))
```

Output:

```text
2
```

`count()` does not expose a range argument in the current Noki wrapper.

## 8. Replacing values

### `replace(old_value, new_value)`

Replaces every occurrence of `old_value` with `new_value` and returns the number of replacements.

```noki
numbers = Array("int", [1, 2, 2, 3, 2])
replaced = numbers.replace(2, 9)

println(replaced)
println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
println(numbers.get(4))
```

Output:

```text
3
1
9
9
3
9
```

### Limit the number of replacements

Pass `times` as the third argument after the old and new values:

```noki
numbers = Array("int", [2, 2, 2, 2])
replaced = numbers.replace(2, 9, 2)
```

At most two occurrences are replaced. `times` must be a non-negative integer. A value of `0` performs no replacements.

### Replace within a range

Pass a two-integer vector or two integer positions:

```noki
numbers.replace(2, 9, [1, 4])
# Equivalent:
numbers.replace(2, 9, 1, 4)
```

The range follows `[from, until)`. The method returns the number of elements replaced. A dedicated `replace(Array, Array)` overload is also provided for replacing nested Arrays using structural equality.

## 9. Removing elements

### `remove(value, interval)`

Removes **all** occurrences of `value` within the specified range. The range must be supplied as a vector containing exactly two integers.

```noki
numbers = Array("int", [1, 2, 3, 2, 4, 2])
removed = numbers.remove(2, [0, 5])

println(removed)
println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
```

Output:

```text
2
1
3
4
2
```

### `remove(value, from_position, until_position)`

The same operation can be written with two integer positions:

```noki
numbers = Array("int", [1, 2, 3, 2, 4, 2])
removed = numbers.remove(2, 0, 5)
```

The end position is exclusive. Elements outside the range are not inspected. The relative order of the remaining elements is preserved. The method returns the number of removed elements.

Unlike `find()` and `replace()`, `remove()` requires an explicit interval in the current Noki interface.

## 10. Removing and retrieving elements with `pop()`

### `pop(position)`

Removes the element at `position` and returns that element.

```noki
numbers = Array("int", [10, 20, 30])
value = numbers.pop(1)

println(value)
println(numbers.get(0))
println(numbers.get(1))
```

Output:

```text
20
10
30
```

Negative positions are supported.

### `pop(from_position, until_position)`

Removes the range `[from_position, until_position)` and returns the removed values as a new Noki vector.

```noki
numbers = Array("int", [10, 20, 30, 40, 50])
removed = numbers.pop(1, 4)

println(removed)
println(numbers.get(0))
println(numbers.get(1))
```

Output:

```text
[20, 30, 40]
10
50
```

The second argument is an exclusive end position. Unlike `remove()`, this overload returns the removed elements, not a removal count.

## 11. Converting the element type

### `convertto(new_type)`

Attempts to convert every element to a new type. The operation supports conversions between the four scalar types: `int`, `float`, `bool` and `string`.

```noki
numbers = Array("int", [1, 2, 3])
numbers.convertto("string")

println(numbers.getType())
println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
```

Output:

```text
string
1
2
3
```

The displayed values are now strings, even though their printed representation looks numeric.

Supported conversion rules:

| Target type | Accepted source values |
|---|---|
| `int` | `int`; `bool` (`true` → `1`, `false` → `0`); finite whole-number `float`; decimal integer `string` |
| `float` | `float`; `int`; `bool` (`true` → `1.0`, `false` → `0.0`); numeric `string` |
| `bool` | `bool`; `int` (`0` → `false`, other values → `true`); `float` (`0.0` → `false`, other values → `true`); exactly `"true"`, `"false"`, `"1"` or `"0"` as a string |
| `string` | `string`; `int`; `float`; `bool` (`"true"` or `"false"`) |

Conversions from or to composite types (`vector`, `array` and `object`) are not supported. Conversion can also fail when a value cannot be represented in the target type. For example, a fractional float cannot be converted to `int`.

`convertto()` changes the Array and returns `null` on success.

## 12. Sorting

### `sort()`

Sorts the Array in ascending order. The current implementation supports:

- `Array("int")`
- `Array("float")`
- `Array("string")`
- `Array("vector")`, subject to the restrictions below

```noki
numbers = Array("int", [8, 2, 5, 1])
numbers.sort()

println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
```

Output:

```text
1
2
5
8
```

Sorting uses a stable sort, so the relative order of equal elements is preserved.

### Sorting an `Array<vector>`

An `Array<vector>` is sorted lexicographically: elements are compared from left to right, and the first differing element determines the order. If all shared elements are equal, the shorter vector comes first.

The following conditions apply:

1. Each non-empty nested vector must contain only one scalar type: `int`, `float` or `string`.
2. All non-empty vectors in the same Array must use the same scalar type.
3. Empty vectors are allowed and are placed before non-empty vectors.
4. A null vector cannot be sorted.

For floating-point Arrays, `NaN` values are placed after the other float values.

`bool`, `array` and `object` Arrays cannot be sorted in this version. The current API also does not accept a Noki comparator function.

`sort()` modifies the Array and returns `null` on success.

## 13. Clearing an Array

### `clear()`

Removes every element while keeping the Array's declared type.

```noki
numbers = Array("int", [1, 2, 3])
numbers.clear()

println(numbers.empty())
println(numbers.getType())
```

Output:

```text
true
int
```

`clear()` returns `null`.

## 14. Equality used by search and replacement operations

The library uses its own equality rules for `find()`, `count()`, `replace()` and `remove()`; no comparison callback is required.

| Value category | Equality rule |
|---|---|
| `int` and `float` | Numeric equality is supported across the two types when the float represents an exact whole integer. |
| `bool` | Boolean equality. |
| `string` | Exact string-content equality. |
| `vector` | Deep equality, comparing elements recursively. |
| `array` | Structural equality: same Array element type, same size and equal elements recursively. |
| `object` | Instance identity, not equality of object fields. |

For example, an integer value can match an equal whole-number float during a search. This does not mean that an `Array<int>` accepts a float when appending or modifying an element: storage type checks remain strict.

## 15. Method reference

| Method | Purpose | Return value |
|---|---|---|
| `getType()` | Gets the element type name | `string` |
| `size()` | Gets the number of elements | `int` |
| `empty()` | Checks whether the Array is empty | `bool` |
| `get(position)` | Reads an element | Element value |
| `modify(position, value)` | Replaces one element | `null` |
| `find(value)` | Finds the first occurrence | Index or `-1` |
| `find(value, from)` | Searches from a position to the end | Index or `-1` |
| `find(value, interval)` | Searches a range | Index or `-1` |
| `find(value, from, until)` | Searches a range | Index or `-1` |
| `count(value)` | Counts all occurrences | `int` |
| `replace(old, new)` | Replaces all occurrences | Number replaced (`int`) |
| `replace(old, new, times)` | Replaces up to `times` occurrences | Number replaced (`int`) |
| `replace(old, new, interval)` | Replaces within a range | Number replaced (`int`) |
| `replace(old, new, from, until)` | Replaces within a range | Number replaced (`int`) |
| `convertto(type)` | Converts the stored element type | `null` |
| `append(value)` | Adds one element | `null` |
| `add(value)` | Alias of `append()` | `null` |
| `extend(Array/vector)` | Adds all source elements | `null` |
| `remove(value, interval)` | Removes matching elements in a range | Number removed (`int`) |
| `remove(value, from, until)` | Removes matching elements in a range | Number removed (`int`) |
| `pop(position)` | Removes and returns one element | Element value |
| `pop(from, until)` | Removes and returns a range | Noki vector |
| `clear()` | Removes all elements | `null` |
| `sort()` | Sorts supported element types | `null` |

## 16. Current interface limitations

This manual documents the Noki-facing interface in `nokilibs/libnoki/array.noki`, not every method declared by the underlying C++ class. In particular, the current Noki wrapper does **not** expose `insert()` or `reserve()`. Do not assume that a C++ method is available from Noki unless it is registered or forwarded by the wrapper.

Other current limitations:

- `count()` searches the entire Array; it has no range overload in the Noki wrapper.
- `remove()` requires an explicit interval.
- `sort()` does not support `bool`, `array` or `object` element types.
- A custom Noki comparison function cannot be passed to `sort()`.

---

**Source files consulted:**

- `nokilibs/libnoki/array.noki` — public Noki class, constructors, helper functions and method overloads.
- `nokilibs/libcpp/array/array.hpp` — native Array type and operation declarations.
- `nokilibs/libcpp/array/array.cpp` — validation, index/range handling, equality, conversions and sorting behaviour.
