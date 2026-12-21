# libMax7219

What it does, and why.

## Example

```cpp
#include <libmax7219.hpp>

libMax7219 example;
example.setValue(3);
```

## API

* `uint32_t value() const` : ...
* `void setValue(uint32_t newValue)` : ...

## How the application uses it

Initialisation, what to call when (eg. from a periodic tick), what to do with the results.

## Interrupts

Which functions may be called from an interrupt.

## Memory usage

RAM per instance, flash, no dynamic memory.

## Unit tests

[tests/generic/test_libmax7219.cpp](../tests/generic/test_libmax7219.cpp) covers : ...
