#pragma once
#include <Arduino.h>
namespace pins {
constexpr uint32_t scanStep = PA8, scanDir = PB0, scanEnable = PB1;
constexpr uint32_t resetStep = PA9, resetDir = PB2, resetEnable = PB3;
constexpr uint32_t front = PC0, rear = PC1, top = PC2, bottom = PC3,
                   cover = PC4, estop = PC5;
constexpr uint32_t permit = PC6, fan = PB4, sda = PB9, scl = PB8;
// UART4; PC10/PC11 plain variants, not the USART3 ALT1 variants.
constexpr uint32_t hostRx = PC11, hostTx = PC10;
constexpr bool scanPositiveHigh = false, resetPositiveHigh = false;
} // namespace pins
