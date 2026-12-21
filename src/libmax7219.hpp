// #########################################################################################
// ### Copyright (c) 2026 Strooom                                                        ###
// ### SPDX-License-Identifier: MIT                                                      ###
// #########################################################################################

#pragma once
#include <cstdint>

class libMax7219 {
  public:
    uint32_t value() const { return currentValue; }
    void setValue(uint32_t newValue) { currentValue = newValue; }

  private:
    uint32_t currentValue{0};
};
