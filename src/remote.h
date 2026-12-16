#pragma once
#include <stdint.h>
#include <string>
#include "actions.h"
#include "input.h"

// Turns normalized key state into Samsung IR transmissions:
//  - edge detection + layer resolution through keymap
//  - long-press actions (e.g. hold P = legacy power, hold BSP = exit)
//  - accelerated auto-repeat for arrows / volume / channel / seek
//  - channel digit buffer that auto-confirms with OK
class Remote {
public:
    static constexpr uint32_t kChannelCommitMs = 1300;

    void begin();
    void update(const KeyState& keys, uint32_t now);

    Action lastAction() const { return lastAction_; }
    uint32_t lastActionAt() const { return lastActionAt_; }
    uint8_t lastCode() const { return lastCode_; }
    uint32_t txCount() const { return txCount_; }
    uint32_t txAt() const { return txAt_; }

    bool channelPending() const { return !chan_.empty(); }
    const std::string& channelBuffer() const { return chan_; }
    uint32_t channelDeadline() const { return chanDeadline_; }

private:
    void fire(Action a, uint32_t now, bool repeat);
    void send(uint8_t code);
    void commitChannel();
    void cancelChannel();
    void firePendingTap(uint32_t now);

    KeyState prev_;

    Action lastAction_    = Action::None;
    uint32_t lastActionAt_ = 0;
    uint8_t lastCode_     = 0;
    uint32_t txCount_     = 0;
    uint32_t txAt_        = 0;

    // Tap/hold key (one with a hold binding, e.g. P or BSP) that is down and not
    // yet decided: released before kHoldMs -> tap action, still down at kHoldMs ->
    // hold action. Exactly one of the two is sent, never both.
    uint8_t pendingKey_   = 0;
    Action pendingTap_    = Action::None;
    Action pendingHold_   = Action::None;
    uint32_t pendingAt_   = 0;

    uint8_t repeatKey_     = 0;
    Action repeatAction_   = Action::None;
    uint32_t repeatStart_  = 0;
    uint32_t repeatNext_   = 0;

    // Channel entry ("1", "2", ... then OK after a short idle).
    std::string chan_;
    uint32_t chanDeadline_ = 0;
};
