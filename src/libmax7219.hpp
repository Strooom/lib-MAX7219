// #########################################################################################
// ### Copyright (c) 2026 Strooom                                                        ###
// ### SPDX-License-Identifier: MIT                                                      ###
// #########################################################################################

#pragma once
#include <cstdint>

// Sends length bytes over SPI, MSB first, within one CS (LOAD) pulse : CS low, the bytes, CS high. Handles the SPI
// settings, timing and any extra delays of the platform. Returns true when the bytes were sent.
using spiWriteBytesFunction = bool (*)(const uint8_t* data, uint32_t length);

class max7219 {
  public:
    static constexpr uint8_t numberOfDigits{4};
    static constexpr uint8_t defaultIntensity{7};
    static constexpr uint8_t maxIntensity{15};

    // Segment bits in no-decode mode, datasheet table 6
    static constexpr uint8_t segmentDP{0x80};
    static constexpr uint8_t segmentA{0x40};
    static constexpr uint8_t segmentB{0x20};
    static constexpr uint8_t segmentC{0x10};
    static constexpr uint8_t segmentD{0x08};
    static constexpr uint8_t segmentE{0x04};
    static constexpr uint8_t segmentF{0x02};
    static constexpr uint8_t segmentG{0x01};

    enum class registerAddress : uint8_t {
        noOperation = 0x00,
        digit0      = 0x01,
        digit1      = 0x02,
        digit2      = 0x03,
        digit3      = 0x04,
        digit4      = 0x05,
        digit5      = 0x06,
        digit6      = 0x07,
        digit7      = 0x08,
        decodeMode  = 0x09,
        intensity   = 0x0A,
        scanLimit   = 0x0B,
        shutdown    = 0x0C,
        displayTest = 0x0F,
    };

    // Stores the SPI write function and configures the MAX7219 completely : its registers can not be relied on after
    // power up. Ends with a blank display in normal operation, at the default intensity.
    void initialize(spiWriteBytesFunction newSpiWriteBytes) {
        spiWriteBytes = newSpiWriteBytes;
        writeRegister(registerAddress::displayTest, 0x00);
        writeRegister(registerAddress::scanLimit, numberOfDigits - 1);
        writeRegister(registerAddress::decodeMode, 0x00);        // no decode : the segments come from characterToSegments()
        writeRegister(registerAddress::intensity, defaultIntensity);
        for (uint8_t position = 0; position < numberOfDigits; position++) {
            segmentBuffer[position] = 0x00;
        }
        dirtyDigits = allDigits;
        refresh();
        wakeUp();
    }

    bool isInitialized() const { return spiWriteBytes != nullptr; }

    // 0 .. 15, higher values are clamped to 15
    void setIntensity(uint8_t level) { writeRegister(registerAddress::intensity, (level > maxIntensity) ? maxIntensity : level); }
    void shutdown() { writeRegister(registerAddress::shutdown, 0x00); }
    void wakeUp() { writeRegister(registerAddress::shutdown, 0x01); }
    void displayTest(bool on) { writeRegister(registerAddress::displayTest, on ? 0x01 : 0x00); }

    // The functions below only change the display buffer : refresh() sends the changes to the MAX7219.
    // Position 0 is the leftmost digit. Positions out of range are ignored.

    void clear() {
        for (uint8_t position = 0; position < numberOfDigits; position++) {
            setSegments(position, 0x00);
        }
    }

    void setSegments(uint8_t position, uint8_t segments) {
        if (position >= numberOfDigits) {
            return;
        }
        if (segmentBuffer[position] != segments) {
            segmentBuffer[position] = segments;
            dirtyDigits |= static_cast<uint8_t>(1U << position);
        }
    }

    uint8_t segments(uint8_t position) const { return (position < numberOfDigits) ? segmentBuffer[position] : 0x00; }

    // value 0 .. 15 shows 0 .. 9, A, b, C, d, E, F. Higher values show a blank digit.
    void setDigit(uint8_t position, uint8_t value, bool decimalPoint = false) {
        static constexpr char hexCharacters[] = "0123456789ABCDEF";
        char character                        = (value < 16) ? hexCharacters[value] : ' ';
        setCharacter(position, character, decimalPoint);
    }

    void setCharacter(uint8_t position, char character, bool decimalPoint = false) { setSegments(position, static_cast<uint8_t>(characterToSegments(character) | (decimalPoint ? segmentDP : 0x00))); }

    // Right-aligned, -999 .. 9999. Out of range shows "----".
    void print(int32_t value) {
        uint8_t newSegments[numberOfDigits]{};
        if ((value < minimumPrintValue) || (value > maximumPrintValue)) {
            for (uint8_t position = 0; position < numberOfDigits; position++) {
                newSegments[position] = characterToSegments('-');
            }
        } else {
            bool negative      = (value < 0);
            uint32_t magnitude = static_cast<uint32_t>(negative ? -value : value);
            uint8_t position   = numberOfDigits;
            do {
                position--;
                newSegments[position] = characterToSegments(static_cast<char>('0' + (magnitude % 10U)));
                magnitude /= 10U;
            } while (magnitude > 0U);
            if (negative) {
                newSegments[position - 1U] = characterToSegments('-');
            }
        }
        setAllSegments(newSegments);
    }

    // Left-aligned, the first 4 characters. A '.' lights the decimal point of the character before it, eg. "12.34". A
    // '.' with no character before it, or after another '.', takes a digit of its own. nullptr shows a blank display.
    void print(const char* text) {
        uint8_t newSegments[numberOfDigits]{};
        if (text != nullptr) {
            uint8_t position         = 0;
            bool decimalPointIsTaken = true;        // at the start there is no character to add the '.' to
            for (; *text != '\0'; text++) {
                if ((*text == '.') && !decimalPointIsTaken) {
                    newSegments[position - 1U] |= segmentDP;
                    decimalPointIsTaken = true;
                    continue;
                }
                if (position >= numberOfDigits) {
                    break;
                }
                newSegments[position] = characterToSegments(*text);
                decimalPointIsTaken   = (*text == '.');
                position++;
            }
        }
        setAllSegments(newSegments);
    }

    // Sends the digits that changed since the last refresh, one register write each
    void refresh() {
        if (!isInitialized()) {
            return;
        }
        for (uint8_t position = 0; position < numberOfDigits; position++) {
            if ((dirtyDigits & (1U << position)) != 0U) {
                writeRegister(digitRegister(position), segmentBuffer[position]);
            }
        }
        dirtyDigits = 0;
    }

    // The segments of a character : 0..9, the letters A b C d E F H L n o P r u (upper or lower case), '-', '_', '.'
    // and ' '. Any other character is blank.
    static constexpr uint8_t characterToSegments(char character) {
        switch (character) {
            case '0':
                return segmentA | segmentB | segmentC | segmentD | segmentE | segmentF;
            case '1':
                return segmentB | segmentC;
            case '2':
                return segmentA | segmentB | segmentD | segmentE | segmentG;
            case '3':
                return segmentA | segmentB | segmentC | segmentD | segmentG;
            case '4':
                return segmentB | segmentC | segmentF | segmentG;
            case '5':
                return segmentA | segmentC | segmentD | segmentF | segmentG;
            case '6':
                return segmentA | segmentC | segmentD | segmentE | segmentF | segmentG;
            case '7':
                return segmentA | segmentB | segmentC;
            case '8':
                return segmentA | segmentB | segmentC | segmentD | segmentE | segmentF | segmentG;
            case '9':
                return segmentA | segmentB | segmentC | segmentD | segmentF | segmentG;
            case 'A':
            case 'a':
                return segmentA | segmentB | segmentC | segmentE | segmentF | segmentG;
            case 'B':
            case 'b':
                return segmentC | segmentD | segmentE | segmentF | segmentG;
            case 'C':
            case 'c':
                return segmentA | segmentD | segmentE | segmentF;
            case 'D':
            case 'd':
                return segmentB | segmentC | segmentD | segmentE | segmentG;
            case 'E':
            case 'e':
                return segmentA | segmentD | segmentE | segmentF | segmentG;
            case 'F':
            case 'f':
                return segmentA | segmentE | segmentF | segmentG;
            case 'H':
            case 'h':
                return segmentB | segmentC | segmentE | segmentF | segmentG;
            case 'L':
            case 'l':
                return segmentD | segmentE | segmentF;
            case 'N':
            case 'n':
                return segmentC | segmentE | segmentG;
            case 'O':
            case 'o':
                return segmentC | segmentD | segmentE | segmentG;
            case 'P':
            case 'p':
                return segmentA | segmentB | segmentE | segmentF | segmentG;
            case 'R':
            case 'r':
                return segmentE | segmentG;
            case 'U':
            case 'u':
                return segmentC | segmentD | segmentE;
            case '-':
                return segmentG;
            case '_':
                return segmentD;
            case '.':
                return segmentDP;
            default:
                return 0x00;
        }
    }

  private:
    static constexpr uint8_t allDigits{(1U << numberOfDigits) - 1U};
    static constexpr int32_t minimumPrintValue{-999};
    static constexpr int32_t maximumPrintValue{9999};

    // Position 0 (left) .. 3 (right) to the MAX7219 digit registers : change here for other wiring
    static constexpr registerAddress digitRegister(uint8_t position) { return static_cast<registerAddress>(static_cast<uint8_t>(registerAddress::digit0) + position); }

    void setAllSegments(const uint8_t (&newSegments)[numberOfDigits]) {
        for (uint8_t position = 0; position < numberOfDigits; position++) {
            setSegments(position, newSegments[position]);
        }
    }

    // The result of spiWriteBytes() is intentionally ignored in this version
    void writeRegister(registerAddress address, uint8_t value) {
        if (!isInitialized()) {
            return;
        }
        const uint8_t frame[2]{static_cast<uint8_t>(address), value};
        (void)spiWriteBytes(frame, sizeof(frame));
    }

    spiWriteBytesFunction spiWriteBytes{nullptr};
    uint8_t segmentBuffer[numberOfDigits]{};
    uint8_t dirtyDigits{0};
};
