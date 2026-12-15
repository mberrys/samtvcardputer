#include "keymap.h"

namespace keymap {

// Single source of truth for the remote's button assignments.
//   layer 0 (base) — available on every key press
//   layer 1 (fn)   — fires instead of the base binding while FN is held
//   layer 2 (opt)  — fires instead of the base binding while OPT is held
static const KeyBinding kBindings[] = {
    // ---- navigation -------------------------------------------------------
    {'w', kLayerBase, Action::Up, Action::None},
    {'a', kLayerBase, Action::Left, Action::None},
    {'s', kLayerBase, Action::Down, Action::None},
    {'d', kLayerBase, Action::Right, Action::None},
    {key::Space, kLayerBase, Action::Ok, Action::None},
    {key::Enter, kLayerBase, Action::Ok, Action::None},
    {key::Backspace, kLayerBase, Action::Back, Action::Exit},  // hold: EXIT

    // ---- TV control -------------------------------------------------------
    {'p', kLayerBase, Action::Power, Action::PowerLegacy},  // hold: legacy 0x02 power
    {'m', kLayerBase, Action::Mute, Action::None},
    {'h', kLayerBase, Action::Home, Action::None},
    {'x', kLayerBase, Action::Source, Action::None},
    {'o', kLayerBase, Action::Settings, Action::None},
    {'e', kLayerBase, Action::Exit, Action::None},
    {'t', kLayerBase, Action::Tools, Action::None},
    {'g', kLayerBase, Action::Guide, Action::None},
    {'i', kLayerBase, Action::Info, Action::None},

    // ---- volume / channel ---------------------------------------------------
    {'=', kLayerBase, Action::VolUp, Action::None},
    {'-', kLayerBase, Action::VolDown, Action::None},
    {'.', kLayerBase, Action::ChUp, Action::None},
    {',', kLayerBase, Action::ChDown, Action::None},
    {'q', kLayerBase, Action::PreCh, Action::None},
    {'l', kLayerBase, Action::ChList, Action::None},

    // ---- media / apps / extras ---------------------------------------------
    {'k', kLayerBase, Action::PlayPause, Action::None},
    {'r', kLayerBase, Action::Rewind, Action::None},
    {'f', kLayerBase, Action::FastForward, Action::None},
    {';', kLayerBase, Action::Stop, Action::None},
    {'n', kLayerBase, Action::Netflix, Action::None},
    {'z', kLayerBase, Action::Sleep, Action::None},
    {'c', kLayerBase, Action::Subtitle, Action::None},

    // ---- page switching ------------------------------------------------------
    {key::Tab, kLayerBase, Action::PageNext, Action::None},
    {']', kLayerBase, Action::PageNext, Action::None},
    {'[', kLayerBase, Action::PagePrev, Action::None},

    // ---- digits (channel entry builds a buffer, auto-commits with OK) ------
    {'0', kLayerBase, Action::Digit0, Action::None},
    {'1', kLayerBase, Action::Digit1, Action::None},
    {'2', kLayerBase, Action::Digit2, Action::None},
    {'3', kLayerBase, Action::Digit3, Action::None},
    {'4', kLayerBase, Action::Digit4, Action::None},
    {'5', kLayerBase, Action::Digit5, Action::None},
    {'6', kLayerBase, Action::Digit6, Action::None},
    {'7', kLayerBase, Action::Digit7, Action::None},
    {'8', kLayerBase, Action::Digit8, Action::None},
    {'9', kLayerBase, Action::Digit9, Action::None},

    // ---- FN layer: discrete inputs & extras ---------------------------------
    {'1', kLayerFn, Action::Hdmi1, Action::None},
    {'2', kLayerFn, Action::Hdmi2, Action::None},
    {'3', kLayerFn, Action::Hdmi3, Action::None},
    {'4', kLayerFn, Action::Hdmi4, Action::None},
    {'0', kLayerFn, Action::PowerOff, Action::None},
    {'p', kLayerFn, Action::PowerLegacy, Action::None},
    {'h', kLayerFn, Action::Ambient, Action::None},
    {'n', kLayerFn, Action::Prime, Action::None},
    {'i', kLayerFn, Action::Browser, Action::None},
    {'o', kLayerFn, Action::PictureMode, Action::None},
    {'m', kLayerFn, Action::SoundMode, Action::None},
    {'t', kLayerFn, Action::EManual, Action::None},

    // ---- OPT layer: teletext / colour keys ----------------------------------
    {'1', kLayerOpt, Action::Red, Action::None},
    {'2', kLayerOpt, Action::Green, Action::None},
    {'3', kLayerOpt, Action::Yellow, Action::None},
    {'4', kLayerOpt, Action::Blue, Action::None},
};

const KeyBinding* bindings() { return kBindings; }
size_t bindingCount() { return sizeof(kBindings) / sizeof(kBindings[0]); }

Binding findInLayer(uint8_t keyToken, uint8_t layer) {
    for (size_t i = 0; i < bindingCount(); ++i) {
        const KeyBinding& b = kBindings[i];
        if (b.key == keyToken && b.layer == layer) {
            Binding out;
            out.tap  = b.tap;
            out.hold = b.hold;
            return out;
        }
    }
    return Binding();
}

Binding lookup(uint8_t keyToken, bool fnHeld, bool optHeld) {
    if (optHeld) {
        Binding b = findInLayer(keyToken, kLayerOpt);
        if (b.tap != Action::None) return b;
    }
    if (fnHeld) {
        Binding b = findInLayer(keyToken, kLayerFn);
        if (b.tap != Action::None) return b;
    }
    return findInLayer(keyToken, kLayerBase);
}

// ---- KEYS page data ---------------------------------------------------------
// Three compact columns shown on the 240x135 helper page. Keep rows in sync
// with kBindings above (the bindings stay the dispatch truth).
static const CheatRow kColNav[] = {
    {"W", "UP"},        {"A", "LEFT"},   {"S", "DOWN"},  {"D", "RIGHT"},
    {"SPC", "OK"},      {"BSP", "BACK"}, {"P", "POWER"}, {"M", "MUTE"},
    {"H", "HOME"},      {"X", "SOURCE"}, {"O", "MENU"},  {"E", "EXIT"},
};
static const CheatRow kColMedia[] = {
    {"G", "GUIDE"},   {"I", "INFO"},   {"T", "TOOLS"},     {"K", "PLAY/PAUSE"},
    {"R", "REWIND"},  {"F", "FORWARD"},{";", "STOP"},      {"N", "NETFLIX"},
    {"Q", "PRE-CH"},  {"L", "CH LIST"},{"Z", "SLEEP"},     {"C", "SUBTITLE"},
};
static const CheatRow kColSmart[] = {
    {"- =", "VOL -/+"},    {", .", "CH -/+"},   {"0-9", "DIGITS"},
    {"TAB", "PAGE +"},     {"fn1-4", "HDMI"},   {"fn0", "PWR OFF"},
    {"fnP", "PWR OLD"},    {"fnH", "AMBIENT"},  {"fnO", "PICTURE"},
    {"fnM", "SOUND"},      {"opt1-4", "R G Y B"}, {"hold BSP", "EXIT"},
};

static const CheatColumn kCheatColumns[] = {
    {"NAV / TV", kColNav, (uint8_t)(sizeof(kColNav) / sizeof(kColNav[0]))},
    {"MEDIA / APPS", kColMedia, (uint8_t)(sizeof(kColMedia) / sizeof(kColMedia[0]))},
    {"SMART LAYERS", kColSmart, (uint8_t)(sizeof(kColSmart) / sizeof(kColSmart[0]))},
};

const CheatColumn* cheatColumns(uint8_t& outCount) {
    outCount = (uint8_t)(sizeof(kCheatColumns) / sizeof(kCheatColumns[0]));
    return kCheatColumns;
}

}  // namespace keymap
