#include "samsung_ir.h"

// Compile-time options must be set before IRremote.hpp is first included.
#define DISABLE_CODE_FOR_RECEIVER     // transmit only: smaller + no receiver state
#define NO_LED_SEND_FEEDBACK_CODE     // no feedback LED toggling while sending
#define SEND_PWM_BY_TIMER             // hardware-timed 38 kHz carrier
#include <IRremote.hpp>

namespace samsung_ir {

void begin() {
    IrSender.begin(kTxPin);
}

void send(uint8_t command, uint8_t repeats) {
    IrSender.sendSamsung(kAddress, command, repeats);
}

}  // namespace samsung_ir
