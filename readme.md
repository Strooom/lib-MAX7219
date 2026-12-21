# lib-max7219

Platform independent C++17 driver for the MAX7219 LED display driver, for a display of 4 seven-segment digits. Header-only, no dynamic memory. The application provides one function, `spiWriteBytes()`, so the driver works on ESP32, STM32, Arduino or any other platform.

* Documentation : [src/libmax7219.md](src/libmax7219.md)
* Development plan : [docs/plan.md](docs/plan.md)
* Datasheet : [docs/MAX7219-MAX7221-datasheet.pdf](docs/MAX7219-MAX7221-datasheet.pdf)

## Use in an application

Add the repository as a submodule and link the CMake target `lib-max7219`, then `#include <libmax7219.hpp>`.

## Development

In the devcontainer :

* `./scripts/test.sh` : unit tests on the host, with coverage
* `./scripts/check-code.sh` : formatting and static analysis
