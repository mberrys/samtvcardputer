#pragma once
#include <stdint.h>
#include <vector>

// Normalized snapshot of the keys held during one poll.
// `keys` holds non-modifier tokens: printable lowercase ASCII, key::Space,
// key::Enter, key::Tab or key::Backspace, in matrix scan order.
struct KeyState {
    bool fn = false;
    bool opt = false;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
    std::vector<uint8_t> keys;

    bool has(uint8_t token) const {
        for (uint8_t k : keys) {
            if (k == token) return true;
        }
        return false;
    }
};

// Merges the physical keyboard with synthetic presses injected over the USB
// console (used by tools/e2e_test.py so the firmware can be exercised without
// pressing real keys).
class Input {
public:
    struct Synthetic {
        std::vector<uint8_t> keys;
        bool fn = false;
        bool opt = false;
        uint32_t releaseAt = 0;
    };

    KeyState poll(uint32_t now);

    // "tap w", "tap fn+1", "tap space" — pressed for durationMs then released.
    bool tap(const char* combo, uint32_t now, uint32_t durationMs = 45);
    // "hold = 900" — held for ms milliseconds (drives auto-repeat / long-press).
    bool hold(const char* combo, uint32_t ms, uint32_t now);

    // Console "keylog on": log every change of the physical keyboard state as
    // "HW +<ms> raw=<n> fn=<0|1> opt=<0|1> keys=<a,b>" (diagnoses real key presses).
    void setHwLog(bool on) { hwLog_ = on; }

private:
    static bool parseCombo(const char* combo, Synthetic& out);
    KeyState readHardware(size_t& rawCount) const;

    std::vector<Synthetic> synthetic_;
    bool hwLog_ = false;
    KeyState lastHw_;
    uint32_t lastHwAt_ = 0;
};
