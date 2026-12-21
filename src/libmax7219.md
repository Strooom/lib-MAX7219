# max7219

Platform independent driver for one MAX7219 driving a display of 4 seven-segment digits (common cathode) with decimal points. The driver does not touch any hardware : the application gives it one function, `spiWriteBytes()`, that sends bytes over SPI. So it works on ESP32, STM32, Arduino or any other platform.

The driver keeps a display buffer in RAM. The display functions only change that buffer; `refresh()` sends the digits that changed to the MAX7219.

## Example

```cpp
#include <libmax7219.hpp>

bool spiWriteBytes(const uint8_t* data, uint32_t length);        // platform specific, see below

max7219 display;

display.initialize(spiWriteBytes);        // blank display, normal operation, default intensity
display.setIntensity(3);
display.print("12.34");
display.refresh();
```

## API

### Control : sent to the MAX7219 at once

* `void initialize(spiWriteBytesFunction spiWriteBytes)` : stores the SPI function and configures every register of the MAX7219 : display test off, scan limit 4 digits, no decode, default intensity (7), blank digits, normal operation.
* `bool isInitialized() const` : `initialize()` was called with a function. Before that, nothing is sent over SPI, but the display buffer works.
* `void setIntensity(uint8_t level)` : 0 (dim) .. 15 (bright), higher values are clamped to 15.
* `void shutdown()` : display off, low power. The MAX7219 keeps its digit data.
* `void wakeUp()` : back to normal operation.
* `void displayTest(bool on)` : all segments on at full intensity, or back to normal.

### Display buffer : sent by `refresh()`

Position 0 is the leftmost digit, position 3 the rightmost. A position out of range is ignored.

* `void clear()` : all digits blank.
* `void setSegments(uint8_t position, uint8_t segments)` : the segments of one digit, as a bit mask : `segmentDP` (bit 7), `segmentA` .. `segmentG` (bit 6 .. bit 0).
* `uint8_t segments(uint8_t position) const` : the segments of one digit in the buffer.
* `void setDigit(uint8_t position, uint8_t value, bool decimalPoint = false)` : value 0 .. 15 shows 0 .. 9, A, b, C, d, E, F. Higher values show a blank digit.
* `void setCharacter(uint8_t position, char character, bool decimalPoint = false)` : see the character set below.
* `void print(int32_t value)` : right-aligned, -999 .. 9999. Out of range shows `----`.
* `void print(const char* text)` : left-aligned, the first 4 characters. A `.` lights the decimal point of the character before it, so `"12.34"` uses 4 digits. A `.` at the start, or after another `.`, takes a digit of its own. `nullptr` shows a blank display.
* `void refresh()` : sends the digits that changed since the last refresh, one SPI write each.
* `static constexpr uint8_t characterToSegments(char character)` : the segments of a character.

Character set : `0` .. `9`, the letters `A b C d E F H L n o P r u` (upper or lower case gives the same), `-`, `_`, `.` and space. Any other character shows a blank digit.

## spiWriteBytes()

```cpp
using spiWriteBytesFunction = bool (*)(const uint8_t* data, uint32_t length);
```

One call is one write to the MAX7219 : drive CS (LOAD) low, send the `length` bytes MSB first, drive CS high. The rising edge of CS latches the data. SPI mode 0, max 10 MHz. The function also handles any extra delays the platform or wiring needs.

It returns `true` when the bytes were sent. This version of the driver ignores the result.

ESP32 (ESP-IDF), with `spics_io_num` set in the device configuration, so the driver handles CS :

```cpp
spi_device_handle_t max7219Device;        // spi_bus_add_device() with mode 0, clock_speed_hz 10 MHz or less

bool spiWriteBytes(const uint8_t* data, uint32_t length) {
    spi_transaction_t transaction{};
    transaction.length    = length * 8;        // in bits
    transaction.tx_buffer = data;
    return spi_device_transmit(max7219Device, &transaction) == ESP_OK;
}
```

STM32 (HAL), with CS on a GPIO :

```cpp
extern SPI_HandleTypeDef hspi1;        // mode 0 (CPOL low, CPHA 1 edge), 8 bit, MSB first, 10 MHz or less

bool spiWriteBytes(const uint8_t* data, uint32_t length) {
    HAL_GPIO_WritePin(MAX7219_CS_GPIO_Port, MAX7219_CS_Pin, GPIO_PIN_RESET);
    HAL_StatusTypeDef status = HAL_SPI_Transmit(&hspi1, const_cast<uint8_t*>(data), static_cast<uint16_t>(length), 10);
    HAL_GPIO_WritePin(MAX7219_CS_GPIO_Port, MAX7219_CS_Pin, GPIO_PIN_SET);
    return status == HAL_OK;
}
```

Arduino :

```cpp
#include <SPI.h>
constexpr uint8_t max7219CsPin{10};        // pinMode(max7219CsPin, OUTPUT) and SPI.begin() in setup()

bool spiWriteBytes(const uint8_t* data, uint32_t length) {
    SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    digitalWrite(max7219CsPin, LOW);
    for (uint32_t index = 0; index < length; index++) {
        SPI.transfer(data[index]);
    }
    digitalWrite(max7219CsPin, HIGH);
    SPI.endTransaction();
    return true;
}
```

## How the application uses it

1. Set up SPI and CS on the platform, then call `initialize()` once.
2. Change the display with `print()`, `setDigit()`, `setCharacter()`, `setSegments()` or `clear()`, as often as needed.
3. Call `refresh()` when the changes should be shown : after the changes, or from a periodic tick. When nothing changed, it sends nothing.

The digit mapping is in `digitRegister()` : position 0 is MAX7219 digit0, position 3 is digit3. For other wiring, change it there.

## Interrupts

No function may be called from an interrupt : they share the display buffer, and they call `spiWriteBytes()`.

## Memory usage

12 bytes of RAM per instance on a 32-bit MCU : the function pointer (4), the display buffer (4), the changed digits (1) and padding. No dynamic memory. The character table is code, no RAM.

## Unit tests

[tests/generic/test_libmax7219.cpp](../tests/generic/test_libmax7219.cpp) uses a fake `spiWriteBytes()` that records every write, and covers : the initialisation sequence, the control registers, clamping of the intensity, refresh of only the changed digits, the mapping of positions to digit registers, positions out of range, the character table, `setDigit()`, `setCharacter()`, `print()` of numbers (including negative and out of range) and of text (including decimal points, long and empty strings, `nullptr`), use before `initialize()`, and SPI errors.
