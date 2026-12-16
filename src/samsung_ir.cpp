#include "samsung_ir.h"

// Compile-time options must be set before IRremote.hpp is first included.
#define DISABLE_CODE_FOR_RECEIVER     // transmit only: smaller + no receiver state
#define NO_LED_SEND_FEEDBACK_CODE     // no feedback LED toggling while sending
#define SEND_PWM_BY_TIMER             // hardware-timed 38 kHz carrier
#include <IRremote.hpp>

namespace samsung_ir {

namespace {
bool g_sentAny     = false;
uint32_t g_lastEnd = 0;  // millis() when the previous frame's stop bit ended
}  // namespace

void begin() {
    IrSender.begin(kTxPin);
}

void send(uint8_t command, uint8_t repeats) {
    if (g_sentAny) {
        uint32_t idle = millis() - g_lastEnd;
        if (idle < kMinGapMs) delay(kMinGapMs - idle);
    }
    IrSender.sendSamsung(kAddress, command, repeats);
    g_lastEnd  = millis();
    g_sentAny  = true;
}

}  // namespace samsung_ir
