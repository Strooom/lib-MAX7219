// #########################################################################################
// ### Copyright (c) 2026 Strooom                                                        ###
// ### SPDX-License-Identifier: MIT                                                      ###
// #########################################################################################
#include <unity.h>
#include <libmax7219.hpp>

void setUp(void) {}
void tearDown(void) {}

void test_initial_value(void) {
    libMax7219 example;
    TEST_ASSERT_EQUAL_UINT32(0, example.value());
}

void test_set_value(void) {
    libMax7219 example;
    example.setValue(3);
    TEST_ASSERT_EQUAL_UINT32(3, example.value());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_value);
    RUN_TEST(test_set_value);
    return UNITY_END();
}
