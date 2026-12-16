#include "input.h"

#include <M5Cardputer.h>
#include <string.h>
#include <strings.h>

#include <string>

#include "keymap.h"
#include "log.h"

namespace {

void pushUnique(std::vector<uint8_t>& v, uint8_t token) {
    for (uint8_t k : v) {
        if (k == token) return;
    }
    v.push_back(token);
}

void mergeInto(KeyState& dst, const KeyState& src) {
    dst.fn |= src.fn;
    dst.opt |= src.opt;
    dst.shift |= src.shift;
    dst.ctrl |= src.ctrl;
    dst.alt |= src.alt;
    for (uint8_t k : src.keys) pushUnique(dst.keys, k);
}

// Tokens are whitespace-free and joined with '+', e.g. "fn+1" or "space".
bool tokenToKey(const char* tok, Input::Synthetic& out) {
    if (strcasecmp(tok, "fn") == 0) {
        out.fn = true;
    } else if (strcasecmp(tok, "opt") == 0) {
        out.opt = true;
    } else if (strcasecmp(tok, "shift") == 0 || strcasecmp(tok, "ctrl") == 0 ||
               strcasecmp(tok, "alt") == 0) {
        // Modifiers other than fn/opt do not alter bindings.
    } else if (strcasecmp(tok, "space") == 0 || strcasecmp(tok, "spc") == 0) {
        out.keys.push_back(key::Space);
    } else if (strcasecmp(tok, "enter") == 0 || strcasecmp(tok, "ret") == 0) {
        out.keys.push_back(key::Enter);
    } else if (strcasecmp(tok, "tab") == 0) {
        out.keys.push_back(key::Tab);
    } else if (strcasecmp(tok, "bsp") == 0 || strcasecmp(tok, "backspace") == 0 ||
               strcasecmp(tok, "del") == 0) {
        out.keys.push_back(key::Backspace);
    } else if (tok[0] != '\0' && tok[1] == '\0' && (uint8_t)tok[0] >= 0x20 &&
               (uint8_t)tok[0] < 0x7F) {
        uint8_t c = (uint8_t)tok[0];
        if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + 32);
        out.keys.push_back(c);
    } else {
        return false;
    }
    return true;
}

}  // namespace

KeyState Input::readHardware(size_t& rawCount) const {
    KeyState s;
    auto& kb = M5Cardputer.Keyboard;
    rawCount = kb.keyList().size();

    // Read the raw matrix codes (value_first) rather than keysState().word so
    // Shift/CapsLock never change which physical key we see.
    for (const auto& pos : kb.keyList()) {
        uint8_t code = (uint8_t)kb.getKeyValue(pos).value_first;
        switch (code) {
            case KEY_FN:         s.fn = true; break;
            case KEY_OPT:        s.opt = true; break;
            case KEY_LEFT_SHIFT: s.shift = true; break;
            case KEY_LEFT_CTRL:  s.ctrl = true; break;
            case KEY_LEFT_ALT:   s.alt = true; break;
            case KEY_TAB:        pushUnique(s.keys, key::Tab); break;
            case KEY_BACKSPACE:  pushUnique(s.keys, key::Backspace); break;
            case KEY_ENTER:      pushUnique(s.keys, key::Enter); break;
            case ' ':            pushUnique(s.keys, key::Space); break;
            default:
                if (code >= 0x20 && code < 0x7F) {
                    if (code >= 'A' && code <= 'Z') code = (uint8_t)(code + 32);
                    pushUnique(s.keys, code);
                }
                break;
        }
    }
    return s;
}

bool Input::parseCombo(const char* combo, Synthetic& out) {
    char buf[48];
    size_t len = strlen(combo);
    if (len == 0 || len >= sizeof(buf)) return false;
    memcpy(buf, combo, len + 1);

    bool any = false;
    char* save = nullptr;
    for (char* tok = strtok_r(buf, "+", &save); tok != nullptr; tok = strtok_r(nullptr, "+", &save)) {
        if (!tokenToKey(tok, out)) return false;
        any = true;
    }
    return any && (out.fn || out.opt || !out.keys.empty());
}

bool Input::tap(const char* combo, uint32_t now, uint32_t durationMs) {
    Synthetic s;
    if (!parseCombo(combo, s)) return false;
    s.releaseAt = now + (durationMs ? durationMs : 1);
    synthetic_.push_back(s);
    return true;
}

bool Input::hold(const char* combo, uint32_t ms, uint32_t now) {
    Synthetic s;
    if (!parseCombo(combo, s)) return false;
    s.releaseAt = now + (ms ? ms : 1);
    synthetic_.push_back(s);
    return true;
}

KeyState Input::poll(uint32_t now) {
    size_t raw = 0;
    KeyState s = readHardware(raw);

    if (hwLog_ && (s.fn != lastHw_.fn || s.opt != lastHw_.opt || s.keys != lastHw_.keys)) {
        std::string names;
        for (uint8_t k : s.keys) {
            if (!names.empty()) names += ',';
            switch (k) {
                case key::Space: names += "space"; break;
                case key::Enter: names += "enter"; break;
                case key::Tab: names += "tab"; break;
                case key::Backspace: names += "bsp"; break;
                default: names += (char)k; break;
            }
        }
        logf("HW +%lu raw=%u fn=%d opt=%d keys=%s", (unsigned long)(now - lastHwAt_),
             (unsigned)raw, (int)s.fn, (int)s.opt, names.c_str());
        lastHw_   = s;
        lastHwAt_ = now;
    }

    for (auto it = synthetic_.begin(); it != synthetic_.end();) {
        if ((int32_t)(now - it->releaseAt) >= 0) {
            it = synthetic_.erase(it);
        } else {
            ++it;
        }
    }
    for (const auto& syn : synthetic_) {
        KeyState add;
        add.fn = syn.fn;
        add.opt = syn.opt;
        add.keys = syn.keys;
        mergeInto(s, add);
    }
    return s;
}
