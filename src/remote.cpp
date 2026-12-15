#include "remote.h"

#include <Arduino.h>

#include "keymap.h"
#include "log.h"
#include "samsung_ir.h"

namespace {

constexpr uint32_t kHoldMs         = 600;   // long-press threshold
constexpr uint32_t kRepeatDelayMs  = 420;   // pause before auto-repeat starts
constexpr uint32_t kVolRepeatMs    = 125;   // volume / channel cadence
constexpr uint32_t kArrowRepeatMs  = 140;   // D-pad cadence
constexpr uint32_t kSeekRepeatMs   = 170;   // rewind / forward cadence
constexpr uint32_t kAccelAfterMs   = 2500;  // hold longer than this -> faster
constexpr size_t   kMaxDigits      = 4;

uint32_t repeatInterval(Action a, uint32_t heldForMs) {
    const ActionInfo& inf = actionInfo(a);
    uint32_t ms = kArrowRepeatMs;
    if (a == Action::VolUp || a == Action::VolDown || a == Action::ChUp || a == Action::ChDown) {
        ms = kVolRepeatMs;
    } else if (a == Action::Rewind || a == Action::FastForward) {
        ms = kSeekRepeatMs;
    }
    (void)inf;
    if (heldForMs >= kAccelAfterMs) ms = (ms * 2) / 3;
    return ms;
}

}  // namespace

void Remote::begin() {
    samsung_ir::begin();
}

void Remote::send(uint8_t code) {
    samsung_ir::send(code, 0);
    lastCode_ = code;
    txCount_++;
    txAt_ = millis();
}

void Remote::commitChannel() {
    chan_.clear();
    chanDeadline_ = 0;
    send(actionInfo(Action::Ok).code);
    logf("TX OK 0x%02X ch-commit", actionInfo(Action::Ok).code);
}

void Remote::fire(Action a, uint32_t now, bool repeat) {
    if (a == Action::None) return;
    const ActionInfo& inf = actionInfo(a);
    lastAction_ = a;
    lastActionAt_ = now;

    if (inf.flags & kUiOnly) {
        logf("UI %s", inf.name);
        return;
    }

    if (isDigitAction(a)) {
        if (chan_.size() >= kMaxDigits) chan_.clear();
        chan_.push_back((char)('0' + digitOf(a)));
        chanDeadline_ = now + kChannelCommitMs;
        send(inf.code);
        logf("TX %s 0x%02X ch=%s", inf.name, inf.code, chan_.c_str());
        return;
    }

    if (!chan_.empty()) {
        if (a == Action::Back) {
            chan_.clear();  // BSP cancels the digit entry (TV sees the same Back)
            chanDeadline_ = 0;
        } else if (a != Action::Ok) {
            commitChannel();  // any other key confirms the typed channel first
        } else {
            chan_.clear();
            chanDeadline_ = 0;
        }
    }

    send(inf.code);
    logf("TX %s 0x%02X%s", inf.name, inf.code, repeat ? " repeat" : "");
}

void Remote::update(const KeyState& keys, uint32_t now) {
    // ---- key-down edges ---------------------------------------------------
    for (uint8_t k : keys.keys) {
        if (prev_.has(k)) continue;
        keymap::Binding b = keymap::lookup(k, keys.fn, keys.opt);
        if (b.tap == Action::None) continue;

        repeatAction_ = Action::None;
        heldKey_      = k;
        holdAction_   = b.hold;
        holdStart_    = now;
        holdFired_    = false;

        fire(b.tap, now, false);

        if (actionInfo(b.tap).flags & kRepeat) {
            repeatKey_    = k;
            repeatAction_ = b.tap;
            repeatStart_  = now;
            repeatNext_   = now + kRepeatDelayMs;
        }
    }

    // ---- long press ---------------------------------------------------------
    if (heldKey_ != 0) {
        if (!keys.has(heldKey_)) {
            heldKey_    = 0;
            holdAction_ = Action::None;
        } else if (holdAction_ != Action::None && !holdFired_ && now - holdStart_ >= kHoldMs) {
            holdFired_    = true;  // one-shot: also suppresses auto-repeat
            repeatAction_ = Action::None;
            Action a      = holdAction_;
            heldKey_      = 0;
            holdAction_   = Action::None;
            fire(a, now, false);
        }
    }

    // ---- auto-repeat --------------------------------------------------------
    if (repeatAction_ != Action::None) {
        if (!keys.has(repeatKey_)) {
            repeatAction_ = Action::None;
        } else if ((int32_t)(now - repeatNext_) >= 0) {
            fire(repeatAction_, now, true);
            repeatNext_ = now + repeatInterval(repeatAction_, now - repeatStart_);
        }
    }

    // ---- channel entry idle commit ------------------------------------------
    if (!chan_.empty() && (int32_t)(now - chanDeadline_) >= 0) {
        commitChannel();
    }

    prev_ = keys;
}
