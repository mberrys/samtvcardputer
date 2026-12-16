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

void Remote::cancelChannel() {
    chan_.clear();
    chanDeadline_ = 0;
}

void Remote::firePendingTap(uint32_t now) {
    if (pendingKey_ == 0) return;
    Action a     = pendingTap_;
    pendingKey_  = 0;
    pendingTap_  = Action::None;
    pendingHold_ = Action::None;
    fire(a, now, false);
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
        // Buffer full: confirm what the TV already received before starting a
        // new entry, so screen and TV never disagree about the typed channel.
        if (chan_.size() >= kMaxDigits) commitChannel();
        chan_.push_back((char)('0' + digitOf(a)));
        chanDeadline_ = now + kChannelCommitMs;
        send(inf.code);
        logf("TX %s 0x%02X ch=%s", inf.name, inf.code, chan_.c_str());
        return;
    }

    if (!chan_.empty()) {
        if (a == Action::Back || a == Action::Exit || a == Action::Ok) {
            // BSP / hold-BSP cancel the digit entry (the TV gets the same
            // Back / Exit); OK confirms it itself.
            cancelChannel();
        } else {
            commitChannel();  // any other key confirms the typed channel first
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

        // Another key went down while a tap/hold key is still undecided: treat
        // that one as a short press so it is not lost.
        firePendingTap(now);
        repeatAction_ = Action::None;

        if (b.hold != Action::None) {
            // Tap/hold key: send nothing yet. The tap code goes out on release,
            // the hold code after kHoldMs, so a long press never sends both
            // (hold P used to send POWER then PWR OLD = two power toggles).
            pendingKey_  = k;
            pendingTap_  = b.tap;
            pendingHold_ = b.hold;
            pendingAt_   = now;
            continue;
        }

        fire(b.tap, now, false);

        if (actionInfo(b.tap).flags & kRepeat) {
            repeatKey_    = k;
            repeatAction_ = b.tap;
            repeatStart_  = now;
            repeatNext_   = now + kRepeatDelayMs;
        }
    }

    // ---- tap/hold resolution ------------------------------------------------
    if (pendingKey_ != 0) {
        if (!keys.has(pendingKey_)) {
            firePendingTap(now);  // released before the threshold -> tap
        } else if (now - pendingAt_ >= kHoldMs) {
            Action a     = pendingHold_;
            pendingKey_  = 0;
            pendingTap_  = Action::None;
            pendingHold_ = Action::None;
            fire(a, now, false);  // one-shot; releasing the key later sends nothing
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
    // Held off while a tap/hold key is undecided: BSP pressed just before the
    // deadline must still be able to cancel instead of racing the auto-commit.
    if (!chan_.empty() && pendingKey_ == 0 && (int32_t)(now - chanDeadline_) >= 0) {
        commitChannel();
    }

    prev_ = keys;
}
