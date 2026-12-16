#pragma once
#include <M5Cardputer.h>
#include <string>
#include "actions.h"
#include "remote.h"

// 240x135 screen UI. Renders into an off-screen M5Canvas sprite and pushes the
// finished frame in one SPI blit; redraws only on state changes or while a
// short animation (key flash, TX pulse, toast, channel countdown) is running.
class Ui {
public:
    static constexpr int kW             = 240;
    static constexpr int kH             = 135;
    static constexpr uint8_t kPageCount = 3;

    void begin();
    void refresh(const Remote& r, uint32_t now);
    void forceRedraw() { dirty_ = true; }

    void setPage(uint8_t p);
    void apply(Action uiAction);
    uint8_t page() const { return page_; }
    uint32_t frames() const { return frames_; }  // rendered frames (debug / e2e idle check)

    // Screenshot stream consumed by tools/readshot.py:
    //   SHOTBEG 240 135
    //   RRRRCCCC    run length + RGB565 pixel, one run per line
    //   SHOTEND
    bool dumpRle(Print& out);

private:
    void render(const Remote& r, uint32_t now);
    void pollBattery(uint32_t now);

    void drawTopBar(const Remote& r, uint32_t now);
    void drawRemotePage(const Remote& r, uint32_t now);
    void drawSmartPage(const Remote& r, uint32_t now);
    void drawKeysPage();

    // widgets
    enum ChipFont : uint8_t { kFontSmall = 0, kFontBold = 1, kFontMedium = 2 };
    void chip(int x, int y, int w, int h, const char* label, const char* hint, uint16_t accent,
              bool active, uint8_t font = kFontSmall, bool danger = false);
    void arrowChip(int x, int y, int w, int h, uint8_t dir, const char* hint, bool active);
    void tile(int x, int y, int w, int h, const char* label, const char* hint, uint16_t accent,
              bool active);
    bool isActive(Action a, const Remote& r, uint32_t now) const;
    const char* pageTitle() const;

    M5Canvas* canvas_ = nullptr;
    uint8_t page_     = 0;
    bool ready_       = false;

    // redraw scheduling
    bool dirty_            = true;
    bool animPending_      = false;  // nextAnimAt_ is only meaningful while set
    uint32_t nextAnimAt_   = 0;
    uint32_t frames_       = 0;
    bool loggedKeyLayout_  = false;

    // snapshot for change detection
    uint8_t snapPage_          = 0xFF;
    uint32_t snapActionAt_     = 0xFFFFFFFFu;
    uint32_t snapTxCount_      = 0xFFFFFFFFu;
    std::string snapChan_;
    uint32_t snapChanDeadline_ = 0;
    int snapBattery_           = -999;
    bool snapCharging_         = false;

    int battery_          = -1;  // percent, -1 = unknown / no battery
    bool charging_        = false;
    uint32_t batteryNextAt_ = 0;
};
