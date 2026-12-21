# lib-max7219 : development plan

A platform independent driver (ESP32, STM32, Arduino, ...) for the MAX7219 LED display driver IC.

## Scope

* One MAX7219, driving one display of 4 seven-segment digits (common cathode), each with a decimal point.
* MAX7219 only : no MAX7221 support.
* No cascaded devices, no 8x8 LED matrix, no text scrolling.
* C++17, header-only, no dynamic memory, no exceptions, no RTTI (the rules of the repo template).

## Hardware interface

The MAX7219 has a 3-wire serial interface (DIN, CLK, LOAD), which is SPI compatible :

* every write is one 16-bit frame : first byte the register address, second byte the data, MSB first
* the data is clocked in on the rising edge of CLK, max 10 MHz
* the frame is latched on the rising edge of LOAD (CS)

The driver does not access any hardware itself. The application passes one function at initialisation :

```cpp
using spiWriteBytesFunction = bool (*)(const uint8_t* data, uint32_t length);
```

`spiWriteBytes()` is responsible for everything platform specific :

* driving CS low, sending `length` bytes MSB first, then driving CS high again : one call is one CS pulse
* the SPI settings (mode 0, max 10 MHz) and timing
* any extra delays the platform or wiring needs

So the driver only ever builds byte frames and hands them to `spiWriteBytes()`.

`spiWriteBytes()` returns `true` when the bytes were sent. This first version intentionally ignores the result : the signature is there so error handling can be added later without changing the platform functions.

## Development phases

### Phase 1 : registers and frames

* `enum class` with the register addresses : noOp `0x00`, digit0..digit7 `0x01..0x08`, decodeMode `0x09`, intensity `0x0A`, scanLimit `0x0B`, shutdown `0x0C`, displayTest `0x0F`.
* `writeRegister(register, value)` : builds the 2-byte frame and calls `spiWriteBytes()`.
* Initialisation : `initialize(spiWriteBytesFunction)` stores the function pointer.

### Phase 2 : control API

* `initialize()` sends the full init sequence, as the register contents after power up cannot be relied on :
  display test off, scan limit 3 (4 digits), decode mode off (raw segments, see phase 4), default intensity, all digits blank, shutdown off (normal operation).
* `setIntensity(uint8_t level)` : 0..15, clamped.
* `shutdown()` / `wakeUp()`.
* `displayTest(bool on)`.
* Scan limit is fixed at 4 digits. With 4 or more digits scanned, the RSET current table of the datasheet does not apply (that is only for 3 digits or fewer).

### Phase 3 : display buffer and refresh

* RAM buffer of 4 bytes, one byte of segments per digit, plus a dirty flag per digit.
* `clear()`, `setSegments(position, segments)`, `refresh()`.
* `refresh()` only sends the digits that changed, so the application decides when the SPI traffic happens (for example from a periodic tick).

### Phase 4 : seven-segment helpers

* Decode mode off : the driver uses its own segment table instead of the MAX7219 Code-B font, as Code-B has no letters A, b, C, d, F.
* Segment bit order (no-decode mode, from the datasheet) : bit 7 = DP, 6 = A, 5 = B, 4 = C, 3 = D, 2 = E, 1 = F, 0 = G.
* Character table : 0..9, A..F, minus, blank, and a few extra letters where they are readable on 7 segments (eg. H, L, P, r, o, n, u).
* `setDigit(position, value, decimalPoint)` : value 0..15.
* `setCharacter(position, character, decimalPoint)`.
* `print(int32_t value)` : right-aligned, -999..9999, out of range shows `----`.
* `print(const char* text)` : the first 4 characters, a '.' merged into the decimal point of the previous digit.
* Digit position 0 is the leftmost digit, position 3 the rightmost : MAX7219 digit0..digit3. The mapping is in one place, so other wiring only needs a change there.

### Phase 5 : unit tests

* A fake `spiWriteBytes()` that records every call, so the tests check the exact bytes and the number of CS pulses.
* Tests for : the init sequence, register frames, clamping of out-of-range arguments, refresh of only the changed digits, the segment table, `print()` of numbers and text including edge cases (negative, out of range, decimal points, short strings), use before `initialize()`.
* On the host : `./scripts/test.sh` (line coverage at least 90 %), and `./scripts/check-code.sh` (clang-format, cppcheck) without findings.

### Phase 6 : documentation and examples

* [src/libmax7219.md](../src/libmax7219.md) : API, example, how the application uses it, interrupts (no function may be called from an interrupt), memory usage.
* Example `spiWriteBytes()` implementations for ESP32 (ESP-IDF `spi_device_transmit`), STM32 (HAL `HAL_SPI_Transmit` with a GPIO for CS) and Arduino (`SPI.transfer`).
* readme and the description in [sbom/sbom.json](../sbom/sbom.json).

## Class sketch

```cpp
class max7219 {
  public:
    void initialize(spiWriteBytesFunction spiWriteBytes);
    void setIntensity(uint8_t level);
    void shutdown();
    void wakeUp();
    void displayTest(bool on);

    void clear();
    void setSegments(uint8_t position, uint8_t segments);
    void setDigit(uint8_t position, uint8_t value, bool decimalPoint = false);
    void setCharacter(uint8_t position, char character, bool decimalPoint = false);
    void print(int32_t value);
    void print(const char* text);
    void refresh();

    static constexpr uint8_t numberOfDigits{4};

  private:
    void writeRegister(registerAddress address, uint8_t value);
    spiWriteBytesFunction spiWriteBytes{nullptr};
    uint8_t segmentBuffer[numberOfDigits]{};
    uint8_t dirtyDigits{0};
};
```

## Decisions

1. `spiWriteBytes()` returns a `bool`, future safe. The first version ignores it.
2. `max7219` is a class with instances, so more than one display is possible later.
3. MAX7219 digit0 is the leftmost digit, digit3 the rightmost.
