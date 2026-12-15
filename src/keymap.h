#pragma once
#include <stddef.h>
#include <stdint.h>
#include "actions.h"

// Key tokens. Printable keys use their lowercase ASCII code; the rest are
// synthetic ids above the ASCII range.
namespace key {
constexpr uint8_t Backspace = 0x80;
constexpr uint8_t Enter     = 0x81;
constexpr uint8_t Tab       = 0x82;
constexpr uint8_t Space     = 0x83;
constexpr uint8_t Fn        = 0x84;
constexpr uint8_t Opt       = 0x85;
constexpr uint8_t Ctrl      = 0x86;
constexpr uint8_t Alt       = 0x87;
constexpr uint8_t Shift     = 0x88;
}  // namespace key

namespace keymap {

constexpr uint8_t kLayerBase = 0;
constexpr uint8_t kLayerFn   = 1;
constexpr uint8_t kLayerOpt  = 2;

struct Binding {
    Action tap  = Action::None;
    Action hold = Action::None;  // fires when the key is held (no auto-repeat after)
};

struct KeyBinding {
    uint8_t key;
    uint8_t layer;
    Action tap;
    Action hold;
};

const KeyBinding* bindings();
size_t bindingCount();

// Resolve a physical key press with the modifier state that was held with it.
Binding lookup(uint8_t keyToken, bool fnHeld, bool optHeld);

// --- Cheat-sheet data rendered on the KEYS page ---------------------------
struct CheatRow {
    const char* key;
    const char* action;
};
struct CheatColumn {
    const char* title;
    const CheatRow* rows;
    uint8_t count;
};
const CheatColumn* cheatColumns(uint8_t& outCount);

}  // namespace keymap
