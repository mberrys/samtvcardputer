#include "ui.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "keymap.h"
#include "log.h"

namespace {

namespace col {
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3));
}
constexpr uint16_t Bg        = rgb(9, 12, 18);
constexpr uint16_t Panel     = rgb(20, 26, 37);
constexpr uint16_t Stroke    = rgb(38, 50, 67);
constexpr uint16_t Divider   = rgb(26, 34, 48);
constexpr uint16_t Text      = rgb(232, 238, 246);
constexpr uint16_t DimLabel  = rgb(122, 138, 160);
constexpr uint16_t KeyHint   = rgb(96, 136, 190);
constexpr uint16_t Accent    = rgb(77, 155, 255);
constexpr uint16_t AccentDim = rgb(30, 52, 86);
constexpr uint16_t Red       = rgb(255, 92, 106);
constexpr uint16_t RedDim    = rgb(92, 34, 42);
constexpr uint16_t Green     = rgb(52, 211, 153);
constexpr uint16_t Yellow    = rgb(250, 204, 21);
constexpr uint16_t BlueSoft  = rgb(96, 165, 250);
constexpr uint16_t Amber     = rgb(255, 176, 32);
constexpr uint16_t AmberDim  = rgb(96, 68, 16);
constexpr uint16_t TxIdle    = rgb(52, 66, 86);
}  // namespace col

constexpr uint32_t kFlashMs = 160;
constexpr uint32_t kToastMs = 900;

// Colours used for the page indicator segments / idle IR LED in the top bar.
constexpr uint16_t kSegIdle = col::rgb(58, 74, 96);
constexpr uint16_t kLedRing = col::rgb(70, 88, 112);

// Top-bar layout, right to left: battery % text must fit "100" (3 x 6 px in
// Font0) inside the 240 px width, so everything else is placed from there.
constexpr int kBatW   = 22;
constexpr int kBatH   = 9;
constexpr int kBatX   = 194;              // text at kBatX+kBatW+5 = 221 .. 238
constexpr int kLedX   = 184;              // r=4 -> 180 .. 188
constexpr int kSegX   = 142;              // 3 segments -> 142 .. 176
constexpr int kSegGap = 12;

struct SmartTile {
    int16_t x, y;
    Action action;
    const char* label;
    const char* hint;
    uint16_t accent;
};

constexpr int16_t kTileW = 56;
constexpr int16_t kTileH = 24;

const SmartTile kSmartTiles[] = {
    // HDMI discrete inputs
    {2, 24, Action::Hdmi1, "HDMI 1", "fn+1", col::Accent},
    {62, 24, Action::Hdmi2, "HDMI 2", "fn+2", col::Accent},
    {122, 24, Action::Hdmi3, "HDMI 3", "fn+3", col::Accent},
    {182, 24, Action::Hdmi4, "HDMI 4", "fn+4", col::Accent},
    // apps & modes
    {2, 52, Action::Netflix, "NETFLIX", "N", col::Accent},
    {62, 52, Action::Prime, "PRIME", "fn+N", col::Accent},
    {122, 52, Action::Ambient, "AMBIENT", "fn+H", col::Accent},
    {182, 52, Action::Browser, "BROWSER", "fn+I", col::Accent},
    // picture / sound / help
    {2, 80, Action::PictureMode, "PICTURE", "fn+O", col::Accent},
    {62, 80, Action::SoundMode, "SOUND", "fn+M", col::Accent},
    {122, 80, Action::EManual, "E-MANUAL", "fn+T", col::Accent},
    {182, 80, Action::PowerOff, "PWR OFF", "fn+0", col::Red},
    // colour keys
    {2, 108, Action::Red, "RED", "opt+1", col::Red},
    {62, 108, Action::Green, "GREEN", "opt+2", col::Green},
    {122, 108, Action::Yellow, "YELLOW", "opt+3", col::Yellow},
    {182, 108, Action::Blue, "BLUE", "opt+4", col::BlueSoft},
};

}  // namespace

// ---------------------------------------------------------------------------
// setup / scheduling
// ---------------------------------------------------------------------------

void Ui::begin() {
    auto& d = M5Cardputer.Display;
    // Cardputer's panel is natively 240x135 landscape (rotation 0 upright).
    d.setRotation(0);
    if (d.width() < d.height()) d.setRotation(1);  // fallback for portrait-native configs
    d.setBrightness(220);
    d.fillScreen(col::Bg);

    canvas_ = new M5Canvas(&M5Cardputer.Display);
    canvas_->setColorDepth(16);
    canvas_->createSprite(kW, kH);
    canvas_->setTextWrap(false);
    canvas_->setTextSize(1);
    canvas_->fillSprite(col::Bg);

    ready_ = true;
    dirty_ = true;
}

void Ui::pollBattery(uint32_t now) {
    if (battery_ >= 0 && (int32_t)(now - batteryNextAt_) < 0) return;
    batteryNextAt_ = now + 5000;
    auto& p        = M5Cardputer.Power;
    int lvl        = (int)p.getBatteryLevel();
    if (lvl < 0 || lvl > 100) lvl = -1;
    bool chg = p.isCharging();
    if (lvl != battery_ || chg != charging_) {
        battery_  = lvl;
        charging_ = chg;
        dirty_    = true;
    }
}

void Ui::setPage(uint8_t p) {
    p = (uint8_t)(p % kPageCount);
    if (p != page_) {
        page_  = p;
        dirty_ = true;
    }
}

void Ui::apply(Action uiAction) {
    if (uiAction == Action::PageNext) {
        setPage((uint8_t)((page_ + 1) % kPageCount));
    } else if (uiAction == Action::PagePrev) {
        setPage((uint8_t)((page_ + kPageCount - 1) % kPageCount));
    }
}

void Ui::refresh(const Remote& r, uint32_t now) {
    if (!ready_) return;
    pollBattery(now);

    bool changed = dirty_ || page_ != snapPage_ || r.lastActionAt() != snapActionAt_ ||
                   r.txCount() != snapTxCount_ || r.channelBuffer() != snapChan_ ||
                   r.channelDeadline() != snapChanDeadline_ || battery_ != snapBattery_ ||
                   charging_ != snapCharging_;
    bool animDue = animPending_ && (int32_t)(now - nextAnimAt_) >= 0;
    if (!changed && !animDue) return;

    render(r, now);

    snapPage_         = page_;
    snapActionAt_     = r.lastActionAt();
    snapTxCount_      = r.txCount();
    snapChan_         = r.channelBuffer();
    snapChanDeadline_ = r.channelDeadline();
    snapBattery_      = battery_;
    snapCharging_     = charging_;
    dirty_            = false;

    // Schedule the next animation frame. "Nothing pending" is an explicit flag:
    // a 0xFFFFFFFF sentinel compares as already due under wrap-safe arithmetic.
    animPending_ = false;
    auto schedule = [&](uint32_t at) {
        if ((int32_t)(at - now) <= 0) return;
        if (!animPending_ || (int32_t)(at - nextAnimAt_) < 0) nextAnimAt_ = at;
        animPending_ = true;
    };
    if (r.channelPending()) schedule(now + 40);  // countdown bar
    schedule(r.lastActionAt() + kFlashMs);        // pressed-key flash
    if (r.txCount() > 0) schedule(r.txAt() + kFlashMs);  // IR LED pulse
    schedule(r.lastActionAt() + kToastMs);        // toast
}

void Ui::render(const Remote& r, uint32_t now) {
    auto& c = *canvas_;
    ++frames_;
    c.fillSprite(col::Bg);
    drawTopBar(r, now);
    switch (page_) {
        case 0: drawRemotePage(r, now); break;
        case 1: drawSmartPage(r, now); break;
        default: drawKeysPage(); break;
    }
    c.pushSprite(0, 0);
}

// ---------------------------------------------------------------------------
// top bar
// ---------------------------------------------------------------------------

const char* Ui::pageTitle() const {
    switch (page_) {
        case 0: return "REMOTE";
        case 1: return "SMART";
        default: return "KEYS";
    }
}

void Ui::drawTopBar(const Remote& r, uint32_t now) {
    auto& c = *canvas_;

    // Brand
    c.setFont(&fonts::DejaVu9);
    c.setTextDatum(textdatum_t::top_left);
    c.setTextColor(col::Accent);
    c.drawString("SAMTV", 6, 3);
    int x = 6 + c.textWidth("SAMTV") + 7;

    // Centre slot: channel entry > toast > page title
    const bool toast = r.lastAction() != Action::None && !isUiAction(r.lastAction()) &&
                       !isDigitAction(r.lastAction()) && !r.channelPending() &&
                       (uint32_t)(now - r.lastActionAt()) < kToastMs;
    if (r.channelPending()) {
        std::string s = "CH " + r.channelBuffer() + "_";
        c.setFont(&fonts::FreeSansBold9pt7b);
        c.setTextDatum(textdatum_t::middle_left);
        c.setTextColor(col::Amber);
        c.drawString(s.c_str(), x, 9);
    } else if (toast) {
        const char* name = actionInfo(r.lastAction()).name;
        c.setFont(&fonts::FreeSansBold9pt7b);
        if (c.textWidth(name) > kSegX - 4 - x) c.setFont(&fonts::Font0);
        c.setTextDatum(textdatum_t::middle_left);
        c.setTextColor(col::Accent);
        c.drawString(name, x, 9);
    } else {
        c.setFont(&fonts::DejaVu9);
        c.setTextDatum(textdatum_t::top_left);
        c.setTextColor(col::Text);
        c.drawString(pageTitle(), x, 3);
    }

    // Page indicator: rounded segments (clearly distinct from the round IR LED)
    for (uint8_t i = 0; i < kPageCount; ++i) {
        int sx = kSegX + i * kSegGap;
        if (i == page_) {
            c.fillRoundRect(sx, 7, 10, 5, 2, col::Accent);
        } else {
            c.fillRoundRect(sx, 8, 9, 3, 1, kSegIdle);
        }
    }

    // IR activity LED: hollow ring when idle, lit green for ~160 ms after a send
    bool pulsing = (uint32_t)(now - r.txAt()) < kFlashMs && r.txCount() > 0;
    if (pulsing) {
        c.fillCircle(kLedX, 9, 4, col::Green);
        c.fillCircle(kLedX, 9, 2, col::rgb(190, 255, 225));
    } else {
        c.drawCircle(kLedX, 9, 3, kLedRing);
        c.fillCircle(kLedX, 9, 1, kLedRing);
    }

    // Battery gauge + percentage
    int bx = kBatX, by = 4, bw = kBatW, bh = kBatH;
    c.drawRoundRect(bx, by, bw, bh, 2, col::DimLabel);
    c.fillRect(bx + bw, by + 2, 2, 5, col::DimLabel);
    if (battery_ >= 0) {
        uint16_t bc = col::Accent;
        if (charging_) {
            bc = col::Green;
        } else if (battery_ <= 15) {
            bc = col::Red;
        } else if (battery_ <= 30) {
            bc = col::Amber;
        }
        int fill = (int)((battery_ * (bw - 4) + 50) / 100);
        if (fill < 1 && battery_ > 0) fill = 1;
        if (fill > 0) c.fillRect(bx + 2, by + 2, fill, bh - 4, bc);

        char pct[4];
        snprintf(pct, sizeof(pct), "%d", battery_);
        c.setFont(&fonts::Font0);
        c.setTextDatum(textdatum_t::middle_left);
        c.setTextColor(charging_ ? col::Green : col::DimLabel);
        c.drawString(pct, bx + bw + 5, 9);
    }

    // Divider (+ channel-entry countdown bar riding on it)
    c.drawLine(0, 19, kW - 1, 19, col::Divider);
    if (r.channelPending()) {
        int32_t remain = (int32_t)(r.channelDeadline() - now);
        if (remain < 0) remain = 0;
        int w = (int)((uint64_t)kW * (uint32_t)remain / Remote::kChannelCommitMs);
        if (w > 0) c.fillRect(0, 19, w, 2, col::Amber);
    }
}

// ---------------------------------------------------------------------------
// widgets
// ---------------------------------------------------------------------------

bool Ui::isActive(Action a, const Remote& r, uint32_t now) const {
    return a != Action::None && r.lastAction() == a &&
           (uint32_t)(now - r.lastActionAt()) < kFlashMs;
}

void Ui::chip(int x, int y, int w, int h, const char* label, const char* hint, uint16_t accent,
              bool act, uint8_t font, bool danger) {
    auto& c = *canvas_;
    uint16_t fill, border, hintCol, labelCol;
    if (act) {
        fill     = accent;
        border   = accent;
        hintCol  = col::Bg;
        labelCol = col::Bg;
    } else if (danger) {
        fill     = col::Panel;
        border   = col::RedDim;
        hintCol  = col::Red;
        labelCol = col::Red;
    } else {
        fill     = col::Panel;
        border   = col::Stroke;
        hintCol  = col::KeyHint;
        labelCol = col::Text;
    }
    c.fillRoundRect(x, y, w, h, 5, fill);
    c.drawRoundRect(x, y, w, h, 5, border);
    if (hint) {
        c.setFont(&fonts::Font0);
        c.setTextDatum(textdatum_t::top_left);
        c.setTextColor(hintCol);
        c.drawString(hint, x + 4, y + 2);
    }
    if (label) {
        c.setTextDatum(textdatum_t::middle_center);
        c.setTextColor(labelCol);
        if (font == kFontBold) {
            c.setFont(&fonts::FreeSansBold9pt7b);
            c.drawString(label, x + w / 2, y + h / 2 + 2);
        } else if (font == kFontMedium) {
            c.setFont(&fonts::DejaVu9);
            c.drawString(label, x + w / 2 + (hint ? 1 : 0), y + h / 2 + 2);
        } else {
            c.setFont(&fonts::Font0);
            c.drawString(label, x + w / 2, y + h / 2 + 4);
        }
    }
}

void Ui::arrowChip(int x, int y, int w, int h, uint8_t dir, const char* hint, bool act) {
    chip(x, y, w, h, nullptr, hint, col::Accent, act);
    auto& c    = *canvas_;
    uint16_t fg = act ? col::Bg : col::Text;
    int cx      = x + w / 2;
    int cy      = y + h / 2 + 3;
    const int r = 6;
    switch (dir) {
        case 0:  // up
            c.fillTriangle(cx, cy - r, cx - r + 1, cy + r - 2, cx + r - 1, cy + r - 2, fg);
            break;
        case 1:  // right
            c.fillTriangle(cx + r, cy, cx - r + 2, cy - r + 1, cx - r + 2, cy + r - 1, fg);
            break;
        case 2:  // down
            c.fillTriangle(cx, cy + r, cx - r + 1, cy - r + 2, cx + r - 1, cy - r + 2, fg);
            break;
        default:  // left
            c.fillTriangle(cx - r, cy, cx + r - 2, cy - r + 1, cx + r - 2, cy + r - 1, fg);
            break;
    }
}

void Ui::tile(int x, int y, int w, int h, const char* label, const char* hint, uint16_t accent,
              bool act) {
    auto& c = *canvas_;
    c.fillRoundRect(x, y, w, h, 5, act ? accent : col::Panel);
    c.drawRoundRect(x, y, w, h, 5, act ? accent : col::Stroke);
    c.setFont(&fonts::Font0);
    c.setTextDatum(textdatum_t::top_left);
    c.setTextColor(act ? col::Bg : accent);
    c.drawString(hint, x + 4, y + 3);
    c.setTextDatum(textdatum_t::middle_center);
    c.setTextColor(act ? col::Bg : col::Text);
    c.drawString(label, x + w / 2, y + h / 2 + 3);
}

// ---------------------------------------------------------------------------
// REMOTE page — the visual remote mirror of the physical key map
// ---------------------------------------------------------------------------

void Ui::drawRemotePage(const Remote& r, uint32_t now) {
    // D-pad (W A S D) + OK on Space / Enter
    arrowChip(35, 24, 30, 24, 0, "W", isActive(Action::Up, r, now));
    arrowChip(3, 50, 30, 24, 3, "A", isActive(Action::Left, r, now));
    chip(35, 50, 30, 24, "OK", nullptr, col::Accent, isActive(Action::Ok, r, now), kFontBold);
    arrowChip(67, 50, 30, 24, 1, "D", isActive(Action::Right, r, now));
    arrowChip(35, 76, 30, 24, 2, "S", isActive(Action::Down, r, now));

    // Bottom row under the D-pad: INFO / EXIT / CH LIST
    chip(3, 102, 30, 24, "INFO", "I", col::Accent, isActive(Action::Info, r, now));
    chip(35, 102, 30, 24, "EXIT", "E", col::Accent, isActive(Action::Exit, r, now));
    chip(67, 102, 30, 24, "LIST", "L", col::Accent, isActive(Action::ChList, r, now));

    // Volume / channel rockers
    chip(101, 24, 52, 24, "VOL +", "=", col::Accent, isActive(Action::VolUp, r, now), kFontMedium);
    chip(101, 50, 52, 24, "VOL -", "-", col::Accent, isActive(Action::VolDown, r, now), kFontMedium);
    chip(101, 76, 52, 24, "CH +", ".", col::Accent, isActive(Action::ChUp, r, now), kFontMedium);
    chip(101, 102, 52, 24, "CH -", ",", col::Accent, isActive(Action::ChDown, r, now), kFontMedium);

    // Quick keys
    chip(157, 24, 39, 24, "PWR", "P", col::Red,
         isActive(Action::Power, r, now) || isActive(Action::PowerLegacy, r, now), kFontSmall, true);
    chip(199, 24, 39, 24, "MUTE", "M", col::Accent, isActive(Action::Mute, r, now));
    chip(157, 50, 39, 24, "HOME", "H", col::Accent, isActive(Action::Home, r, now));
    chip(199, 50, 39, 24, "BACK", "BSP", col::Accent, isActive(Action::Back, r, now));
    chip(157, 76, 39, 24, "SRC", "X", col::Accent, isActive(Action::Source, r, now));
    chip(199, 76, 39, 24, "MENU", "O", col::Accent, isActive(Action::Settings, r, now));
    chip(157, 102, 39, 24, "PLAY", "K", col::Accent, isActive(Action::PlayPause, r, now));
    chip(199, 102, 39, 24, "GUIDE", "G", col::Accent, isActive(Action::Guide, r, now));
}

// ---------------------------------------------------------------------------
// SMART page — discrete inputs, apps and layer shortcuts as a 4x4 tile grid
// ---------------------------------------------------------------------------

void Ui::drawSmartPage(const Remote& r, uint32_t now) {
    for (const SmartTile& t : kSmartTiles) {
        tile(t.x, t.y, kTileW, kTileH, t.label, t.hint, t.accent, isActive(t.action, r, now));
    }
}

// ---------------------------------------------------------------------------
// KEYS page — three-column cheat sheet generated from keymap.cpp
// ---------------------------------------------------------------------------

void Ui::drawKeysPage() {
    auto& c = *canvas_;
    uint8_t nCols = 0;
    const keymap::CheatColumn* cols = keymap::cheatColumns(nCols);
    c.setFont(&fonts::Font0);

    int colX[4] = {0, 0, 0, 0};
    int colW[4] = {0, 0, 0, 0};
    int x       = 4;
    for (uint8_t i = 0; i < nCols && i < 4; ++i) {
        int keyW = 0, actW = 0;
        for (uint8_t rr = 0; rr < cols[i].count; ++rr) {
            keyW = std::max(keyW, c.textWidth(cols[i].rows[rr].key));
            actW = std::max(actW, c.textWidth(cols[i].rows[rr].action));
        }
        int w = std::max(c.textWidth(cols[i].title), keyW + 3 + actW);
        colX[i] = x;
        colW[i] = w;
        x += w + 6;
    }
    if (!loggedKeyLayout_) {
        loggedKeyLayout_ = true;
        logf("KEYS x=%d,%d,%d w=%d,%d,%d end=%d", colX[0], colX[1], colX[2], colW[0], colW[1],
             colW[2], x - 6);
    }

    for (uint8_t i = 0; i < nCols && i < 4; ++i) {
        c.setTextDatum(textdatum_t::top_left);
        c.setTextColor(col::Amber);
        c.drawString(cols[i].title, colX[i], 23);
        c.drawLine(colX[i], 31, colX[i] + colW[i] - 1, 31, col::AmberDim);

        int keyW = 0;
        for (uint8_t rr = 0; rr < cols[i].count; ++rr) {
            keyW = std::max(keyW, c.textWidth(cols[i].rows[rr].key));
        }
        int rowY = 34;
        for (uint8_t rr = 0; rr < cols[i].count; ++rr) {
            c.setTextColor(col::Accent);
            c.drawString(cols[i].rows[rr].key, colX[i], rowY);
            c.setTextColor(col::Text);
            c.drawString(cols[i].rows[rr].action, colX[i] + keyW + 3, rowY);
            rowY += 8;
        }
    }
}

// ---------------------------------------------------------------------------
// screenshot dump
// ---------------------------------------------------------------------------

bool Ui::dumpRle(Print& out) {
    if (!ready_) return false;
    out.printf("SHOTBEG %d %d\n", kW, kH);
    static uint16_t row[kW];
    bool first  = true;
    uint16_t prev = 0;
    uint32_t run  = 0;
    for (int y = 0; y < kH; ++y) {
        canvas_->readRect(0, y, kW, 1, row);
        for (int x = 0; x < kW; ++x) {
            uint16_t px = row[x];
            if (first) {
                prev  = px;
                run   = 1;
                first = false;
            } else if (px == prev) {
                ++run;
            } else {
                out.printf("%04X%04X\n", (unsigned)run, (unsigned)__builtin_bswap16(prev));
                prev = px;
                run  = 1;
            }
        }
    }
    if (run > 0) out.printf("%04X%04X\n", (unsigned)run, (unsigned)__builtin_bswap16(prev));
    out.println("SHOTEND");
    out.flush();
    return true;
}
