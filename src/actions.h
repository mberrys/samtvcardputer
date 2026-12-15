#pragma once
#include <stdint.h>

// Flags describing how an action behaves when its key is held.
enum ActionFlags : uint8_t {
    kRepeat = 1 << 0,  // auto-repeats while the key stays down
    kUiOnly = 1 << 1,  // handled by the UI, never transmitted
};

// X-macro list: id, display label (OSD/toast), Samsung32 command byte, flags.
// Codes are Samsung TV Samsung32 (address 0x07) codes, verified against the
// Flipper-IRDB Samsung remote captures (BN59-01315B, BN59-01358C, TV_Full).
#define SAMTV_ACTIONS(X)                           \
    X(None,         "--",          0x00, 0)        \
    X(Power,        "POWER",       0xE6, 0)        \
    X(PowerLegacy,  "PWR OLD",     0x02, 0)        \
    X(PowerOff,     "PWR OFF",     0x98, 0)        \
    X(Up,           "UP",          0x60, kRepeat)  \
    X(Down,         "DOWN",        0x61, kRepeat)  \
    X(Left,         "LEFT",        0x65, kRepeat)  \
    X(Right,        "RIGHT",       0x62, kRepeat)  \
    X(Ok,           "OK",          0x68, 0)        \
    X(VolUp,        "VOL +",       0x07, kRepeat)  \
    X(VolDown,      "VOL -",       0x0B, kRepeat)  \
    X(Mute,         "MUTE",        0x0F, 0)        \
    X(ChUp,         "CH +",        0x12, kRepeat)  \
    X(ChDown,       "CH -",        0x10, kRepeat)  \
    X(ChList,       "CH LIST",     0x6B, 0)        \
    X(PreCh,        "PRE-CH",      0x13, 0)        \
    X(Home,         "HOME",        0x79, 0)        \
    X(Back,         "BACK",        0x58, 0)        \
    X(Exit,         "EXIT",        0x2D, 0)        \
    X(Source,       "SOURCE",      0x01, 0)        \
    X(Guide,        "GUIDE",       0x4F, 0)        \
    X(Info,         "INFO",        0x1F, 0)        \
    X(Settings,     "MENU",        0x1A, 0)        \
    X(Tools,        "TOOLS",       0x4B, 0)        \
    X(PlayPause,    "PLAY/PAUSE",  0xB9, 0)        \
    X(Play,         "PLAY",        0x47, 0)        \
    X(Pause,        "PAUSE",       0x4A, 0)        \
    X(Stop,         "STOP",        0x46, 0)        \
    X(Rewind,       "REWIND",      0x45, kRepeat)  \
    X(FastForward,  "FORWARD",     0x48, kRepeat)  \
    X(Netflix,      "NETFLIX",     0xF3, 0)        \
    X(Prime,        "PRIME VIDEO", 0xF4, 0)        \
    X(Hdmi1,        "HDMI 1",      0xE9, 0)        \
    X(Hdmi2,        "HDMI 2",      0xBE, 0)        \
    X(Hdmi3,        "HDMI 3",      0xC2, 0)        \
    X(Hdmi4,        "HDMI 4",      0xC5, 0)        \
    X(Red,          "RED",         0x6C, 0)        \
    X(Green,        "GREEN",       0x14, 0)        \
    X(Yellow,       "YELLOW",      0x15, 0)        \
    X(Blue,         "BLUE",        0x16, 0)        \
    X(Ambient,      "AMBIENT",     0xF6, 0)        \
    X(EManual,      "E-MANUAL",    0x3F, 0)        \
    X(Browser,      "BROWSER",     0x37, 0)        \
    X(Sleep,        "SLEEP",       0x03, 0)        \
    X(PictureMode,  "PICTURE",     0x28, 0)        \
    X(SoundMode,    "SOUND",       0x2B, 0)        \
    X(Subtitle,     "SUBTITLE",    0x25, 0)        \
    X(Digit0,       "0",           0x11, 0)        \
    X(Digit1,       "1",           0x04, 0)        \
    X(Digit2,       "2",           0x05, 0)        \
    X(Digit3,       "3",           0x06, 0)        \
    X(Digit4,       "4",           0x08, 0)        \
    X(Digit5,       "5",           0x09, 0)        \
    X(Digit6,       "6",           0x0A, 0)        \
    X(Digit7,       "7",           0x0C, 0)        \
    X(Digit8,       "8",           0x0D, 0)        \
    X(Digit9,       "9",           0x0E, 0)        \
    X(PageNext,     "NEXT PAGE",   0x00, kUiOnly)  \
    X(PagePrev,     "PREV PAGE",   0x00, kUiOnly)

enum class Action : uint8_t {
#define SAMTV_X(id, name, code, flags) id,
    SAMTV_ACTIONS(SAMTV_X)
#undef SAMTV_X
    Count
};

struct ActionInfo {
    const char* name;
    uint8_t code;
    uint8_t flags;
};

const ActionInfo& actionInfo(Action a);

inline bool isDigitAction(Action a) {
    return a >= Action::Digit0 && a <= Action::Digit9;
}
inline uint8_t digitOf(Action a) {
    return (uint8_t)((uint8_t)a - (uint8_t)Action::Digit0);
}
inline Action digitAction(uint8_t d) {
    return (Action)((uint8_t)Action::Digit0 + (d % 10));
}
inline bool isUiAction(Action a) {
    return a == Action::PageNext || a == Action::PagePrev;
}
