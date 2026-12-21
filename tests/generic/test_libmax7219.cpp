// #########################################################################################
// ### Copyright (c) 2026 Strooom                                                        ###
// ### SPDX-License-Identifier: MIT                                                      ###
// #########################################################################################
#include <unity.h>
#include <libmax7219.hpp>

// Fake spiWriteBytes() : records every call (one call is one CS pulse) and the bytes of each call
namespace fakeSpi {
constexpr uint32_t maxCalls{32};
uint32_t numberOfCalls{0};
uint32_t lengths[maxCalls]{};
uint8_t frames[maxCalls][2]{};
bool result{true};

void reset() {
    numberOfCalls = 0;
    result        = true;
}

bool writeBytes(const uint8_t* data, uint32_t length) {
    if (numberOfCalls < maxCalls) {
        lengths[numberOfCalls] = length;
        for (uint32_t index = 0; (index < length) && (index < 2U); index++) {
            frames[numberOfCalls][index] = data[index];
        }
    }
    numberOfCalls++;
    return result;
}
}        // namespace fakeSpi

void assertFrame(uint32_t call, uint8_t address, uint8_t value) {
    TEST_ASSERT_EQUAL_UINT32(2, fakeSpi::lengths[call]);
    TEST_ASSERT_EQUAL_HEX8(address, fakeSpi::frames[call][0]);
    TEST_ASSERT_EQUAL_HEX8(value, fakeSpi::frames[call][1]);
}

void assertSegments(const max7219& display, uint8_t s0, uint8_t s1, uint8_t s2, uint8_t s3) {
    TEST_ASSERT_EQUAL_HEX8(s0, display.segments(0));
    TEST_ASSERT_EQUAL_HEX8(s1, display.segments(1));
    TEST_ASSERT_EQUAL_HEX8(s2, display.segments(2));
    TEST_ASSERT_EQUAL_HEX8(s3, display.segments(3));
}

constexpr uint8_t seg(char character) { return max7219::characterToSegments(character); }
constexpr uint8_t dp{max7219::segmentDP};

void setUp(void) { fakeSpi::reset(); }
void tearDown(void) {}

// --- initialisation and control registers ---

void test_not_initialized_sends_nothing(void) {
    max7219 display;
    TEST_ASSERT_FALSE(display.isInitialized());
    display.setIntensity(3);
    display.shutdown();
    display.wakeUp();
    display.displayTest(true);
    display.print(1234);
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(0, fakeSpi::numberOfCalls);
    assertSegments(display, seg('1'), seg('2'), seg('3'), seg('4'));        // the buffer works without SPI
}

void test_initialize_with_nullptr(void) {
    max7219 display;
    display.initialize(nullptr);
    TEST_ASSERT_FALSE(display.isInitialized());
    TEST_ASSERT_EQUAL_UINT32(0, fakeSpi::numberOfCalls);
}

void test_initialize_sequence(void) {
    max7219 display;
    display.print(88);        // whatever is in the buffer before initialize() is cleared
    display.initialize(fakeSpi::writeBytes);
    TEST_ASSERT_TRUE(display.isInitialized());
    TEST_ASSERT_EQUAL_UINT32(9, fakeSpi::numberOfCalls);
    assertFrame(0, 0x0F, 0x00);        // display test off
    assertFrame(1, 0x0B, 0x03);        // scan limit : 4 digits
    assertFrame(2, 0x09, 0x00);        // no decode
    assertFrame(3, 0x0A, max7219::defaultIntensity);
    assertFrame(4, 0x01, 0x00);        // digit0 .. digit3 blank
    assertFrame(5, 0x02, 0x00);
    assertFrame(6, 0x03, 0x00);
    assertFrame(7, 0x04, 0x00);
    assertFrame(8, 0x0C, 0x01);        // normal operation
    assertSegments(display, 0, 0, 0, 0);
}

void test_spi_error_is_ignored(void) {
    max7219 display;
    fakeSpi::result = false;
    display.initialize(fakeSpi::writeBytes);
    TEST_ASSERT_EQUAL_UINT32(9, fakeSpi::numberOfCalls);
}

void test_set_intensity(void) {
    max7219 display;
    display.initialize(fakeSpi::writeBytes);
    fakeSpi::reset();
    display.setIntensity(0);
    display.setIntensity(15);
    display.setIntensity(16);
    display.setIntensity(255);
    TEST_ASSERT_EQUAL_UINT32(4, fakeSpi::numberOfCalls);
    assertFrame(0, 0x0A, 0);
    assertFrame(1, 0x0A, 15);
    assertFrame(2, 0x0A, 15);
    assertFrame(3, 0x0A, 15);
}

void test_shutdown_wakeup_displaytest(void) {
    max7219 display;
    display.initialize(fakeSpi::writeBytes);
    fakeSpi::reset();
    display.shutdown();
    display.wakeUp();
    display.displayTest(true);
    display.displayTest(false);
    TEST_ASSERT_EQUAL_UINT32(4, fakeSpi::numberOfCalls);
    assertFrame(0, 0x0C, 0x00);
    assertFrame(1, 0x0C, 0x01);
    assertFrame(2, 0x0F, 0x01);
    assertFrame(3, 0x0F, 0x00);
}

// --- display buffer and refresh ---

void test_refresh_sends_only_changed_digits(void) {
    max7219 display;
    display.initialize(fakeSpi::writeBytes);
    fakeSpi::reset();
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(0, fakeSpi::numberOfCalls);

    display.setSegments(1, 0x55);
    display.setSegments(3, 0xAA);
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(2, fakeSpi::numberOfCalls);
    assertFrame(0, 0x02, 0x55);        // position 1 : digit1
    assertFrame(1, 0x04, 0xAA);        // position 3 : digit3

    fakeSpi::reset();
    display.setSegments(1, 0x55);        // unchanged
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(0, fakeSpi::numberOfCalls);
}

void test_position_to_register(void) {
    max7219 display;
    display.initialize(fakeSpi::writeBytes);
    fakeSpi::reset();
    display.print("1234");
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(4, fakeSpi::numberOfCalls);
    assertFrame(0, 0x01, seg('1'));        // position 0, leftmost : digit0
    assertFrame(1, 0x02, seg('2'));
    assertFrame(2, 0x03, seg('3'));
    assertFrame(3, 0x04, seg('4'));        // position 3, rightmost : digit3
}

void test_position_out_of_range(void) {
    max7219 display;
    display.initialize(fakeSpi::writeBytes);
    fakeSpi::reset();
    display.setSegments(4, 0xFF);
    display.setDigit(200, 8);
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(0, fakeSpi::numberOfCalls);
    TEST_ASSERT_EQUAL_HEX8(0, display.segments(4));
}

void test_clear(void) {
    max7219 display;
    display.initialize(fakeSpi::writeBytes);
    display.print(8888);
    display.refresh();
    fakeSpi::reset();
    display.clear();
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(4, fakeSpi::numberOfCalls);
    assertSegments(display, 0, 0, 0, 0);
}

void test_refresh_before_initialize_sends_nothing(void) {
    max7219 display;
    display.setSegments(0, 0xFF);
    display.refresh();
    TEST_ASSERT_EQUAL_UINT32(0, fakeSpi::numberOfCalls);
}

// --- seven segment helpers ---

void test_segment_table(void) {
    TEST_ASSERT_EQUAL_HEX8(0x7E, seg('0'));
    TEST_ASSERT_EQUAL_HEX8(0x30, seg('1'));
    TEST_ASSERT_EQUAL_HEX8(0x6D, seg('2'));
    TEST_ASSERT_EQUAL_HEX8(0x79, seg('3'));
    TEST_ASSERT_EQUAL_HEX8(0x33, seg('4'));
    TEST_ASSERT_EQUAL_HEX8(0x5B, seg('5'));
    TEST_ASSERT_EQUAL_HEX8(0x5F, seg('6'));
    TEST_ASSERT_EQUAL_HEX8(0x70, seg('7'));
    TEST_ASSERT_EQUAL_HEX8(0x7F, seg('8'));
    TEST_ASSERT_EQUAL_HEX8(0x7B, seg('9'));
    TEST_ASSERT_EQUAL_HEX8(0x77, seg('A'));
    TEST_ASSERT_EQUAL_HEX8(0x1F, seg('b'));
    TEST_ASSERT_EQUAL_HEX8(0x4E, seg('C'));
    TEST_ASSERT_EQUAL_HEX8(0x3D, seg('d'));
    TEST_ASSERT_EQUAL_HEX8(0x4F, seg('E'));
    TEST_ASSERT_EQUAL_HEX8(0x47, seg('F'));
    TEST_ASSERT_EQUAL_HEX8(0x37, seg('H'));
    TEST_ASSERT_EQUAL_HEX8(0x0E, seg('L'));
    TEST_ASSERT_EQUAL_HEX8(0x15, seg('n'));
    TEST_ASSERT_EQUAL_HEX8(0x1D, seg('o'));
    TEST_ASSERT_EQUAL_HEX8(0x67, seg('P'));
    TEST_ASSERT_EQUAL_HEX8(0x05, seg('r'));
    TEST_ASSERT_EQUAL_HEX8(0x1C, seg('u'));
    TEST_ASSERT_EQUAL_HEX8(0x01, seg('-'));
    TEST_ASSERT_EQUAL_HEX8(0x08, seg('_'));
    TEST_ASSERT_EQUAL_HEX8(0x80, seg('.'));
    TEST_ASSERT_EQUAL_HEX8(0x00, seg(' '));
    TEST_ASSERT_EQUAL_HEX8(0x00, seg('X'));        // not on the table : blank
    TEST_ASSERT_EQUAL_HEX8(0x00, seg('\0'));
}

void test_segment_table_ignores_case(void) {
    const char upper[] = "ABCDEFHLNOPRU";
    const char lower[] = "abcdefhlnopru";
    for (uint32_t index = 0; index < sizeof(upper) - 1U; index++) {
        TEST_ASSERT_EQUAL_HEX8(seg(upper[index]), seg(lower[index]));
        TEST_ASSERT_NOT_EQUAL(0, seg(upper[index]));
    }
}

void test_set_digit(void) {
    max7219 display;
    display.setDigit(0, 0);
    display.setDigit(1, 9, true);
    display.setDigit(2, 15);
    display.setDigit(3, 16);        // out of range : blank
    assertSegments(display, seg('0'), seg('9') | dp, seg('F'), 0);
    display.setDigit(3, 10);
    TEST_ASSERT_EQUAL_HEX8(seg('A'), display.segments(3));
}

void test_set_character(void) {
    max7219 display;
    display.setCharacter(0, 'H');
    display.setCharacter(1, 'e', true);
    display.setCharacter(2, '?');
    display.setCharacter(3, ' ', true);
    assertSegments(display, seg('H'), seg('E') | dp, 0, dp);
}

void test_print_number(void) {
    max7219 display;
    display.print(0);
    assertSegments(display, 0, 0, 0, seg('0'));
    display.print(42);
    assertSegments(display, 0, 0, seg('4'), seg('2'));
    display.print(9999);
    assertSegments(display, seg('9'), seg('9'), seg('9'), seg('9'));
    display.print(1000);
    assertSegments(display, seg('1'), seg('0'), seg('0'), seg('0'));
    display.print(-5);
    assertSegments(display, 0, 0, seg('-'), seg('5'));
    display.print(-999);
    assertSegments(display, seg('-'), seg('9'), seg('9'), seg('9'));
}

void test_print_number_out_of_range(void) {
    max7219 display;
    const int32_t values[] = {10000, -1000, INT32_MAX, INT32_MIN};
    for (int32_t value : values) {
        display.print(0);
        display.print(value);
        assertSegments(display, seg('-'), seg('-'), seg('-'), seg('-'));
    }
}

void test_print_text(void) {
    max7219 display;
    display.print("AbC");
    assertSegments(display, seg('A'), seg('b'), seg('C'), 0);
    display.print("12345");        // only the first 4
    assertSegments(display, seg('1'), seg('2'), seg('3'), seg('4'));
    display.print("");
    assertSegments(display, 0, 0, 0, 0);
    display.print("8888");
    display.print(nullptr);
    assertSegments(display, 0, 0, 0, 0);
}

void test_print_text_decimal_points(void) {
    max7219 display;
    display.print("12.34");
    assertSegments(display, seg('1'), seg('2') | dp, seg('3'), seg('4'));
    display.print("1.2.3.4.");
    assertSegments(display, seg('1') | dp, seg('2') | dp, seg('3') | dp, seg('4') | dp);
    display.print("1234.5");        // the '.' after the 4th character still belongs to it
    assertSegments(display, seg('1'), seg('2'), seg('3'), seg('4') | dp);
    display.print(".5");        // no character before the '.' : a digit of its own
    assertSegments(display, dp, seg('5'), 0, 0);
    display.print("1..2");        // a second '.' : a digit of its own
    assertSegments(display, seg('1') | dp, dp, seg('2'), 0);
    display.print("....");
    assertSegments(display, dp, dp, dp, dp);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_not_initialized_sends_nothing);
    RUN_TEST(test_initialize_with_nullptr);
    RUN_TEST(test_initialize_sequence);
    RUN_TEST(test_spi_error_is_ignored);
    RUN_TEST(test_set_intensity);
    RUN_TEST(test_shutdown_wakeup_displaytest);
    RUN_TEST(test_refresh_sends_only_changed_digits);
    RUN_TEST(test_position_to_register);
    RUN_TEST(test_position_out_of_range);
    RUN_TEST(test_clear);
    RUN_TEST(test_refresh_before_initialize_sends_nothing);
    RUN_TEST(test_segment_table);
    RUN_TEST(test_segment_table_ignores_case);
    RUN_TEST(test_set_digit);
    RUN_TEST(test_set_character);
    RUN_TEST(test_print_number);
    RUN_TEST(test_print_number_out_of_range);
    RUN_TEST(test_print_text);
    RUN_TEST(test_print_text_decimal_points);
    return UNITY_END();
}
