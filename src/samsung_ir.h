#pragma once
#include <stdint.h>

// Samsung32 infrared transmitter on the Cardputer's IR LED (GPIO44):
// 38 kHz carrier, 16-bit device address 0x0707, 8-bit command + inverted byte.
// One frame is ~69 ms and blocks while it is shifted out.
namespace samsung_ir {

constexpr uint8_t kAddress   = 0x07;  // Samsung TV device address
constexpr uint8_t kTxPin     = 44;
constexpr uint16_t kFrameMs  = 69;
// Idle time enforced between two frames. IRremote returns right after the stop
// bit, so back-to-back sends (e.g. channel-commit OK followed by the next key)
// would otherwise run into each other and the TV drops one. A real Samsung
// remote repeats every 108 ms, i.e. leaves ~40-50 ms of silence per frame.
constexpr uint16_t kMinGapMs = 40;

void begin();
void send(uint8_t command, uint8_t repeats = 0);

}  // namespace samsung_ir
