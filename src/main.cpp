// SAMTV — Samsung Smart TV IR remote for the M5Stack Cardputer.
//
//   hardware : ESP32-S3FN8 · 240x135 ST7789V2 · 56-key keyboard · IR LED on GPIO44
//   protocol : Samsung32 (address 0x07, 38 kHz carrier) via Arduino-IRremote
//   input    : keymap.cpp (base / fn / opt layers, long-press, auto-repeat)
//   ui       : ui.cpp  (REMOTE · SMART · KEYS pages, canvas-blitted 240x135)
//   console  : debug_console.cpp (USB serial test bridge, see tools/e2e_test.py)

#include <Arduino.h>

#include "M5Cardputer.h"
#include "actions.h"
#include "config.h"
#include "debug_console.h"
#include "input.h"
#include "log.h"
#include "remote.h"
#include "samsung_ir.h"
#include "ui.h"

static Input g_input;
static Remote g_remote;
static Ui g_ui;
static DebugConsole g_console;

static uint32_t g_handledActionAt = 0xFFFFFFFFu;

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    Serial.begin(115200);

    g_ui.begin();
    g_remote.begin();
    g_console.begin(&g_input, &g_ui, &g_remote);

    uint32_t now = millis();
    g_ui.refresh(g_remote, now);

    logf("BOOT %s %s", app::kName, app::kVersion);
    logf("SYS display=%dx%d board=%d ir_pin=%d", (int)M5Cardputer.Display.width(),
         (int)M5Cardputer.Display.height(), (int)M5.getBoard(), samsung_ir::kTxPin);
}

void loop() {
    M5Cardputer.update();
    uint32_t now = millis();

    // Serial commands first so a synthetic key injected this tick is processed now.
    g_console.poll(now);

    KeyState keys = g_input.poll(now);
    g_remote.update(keys, now);

    // Page navigation actions never reach the IR LED; hand them to the UI here.
    if (g_remote.lastActionAt() != g_handledActionAt) {
        g_handledActionAt = g_remote.lastActionAt();
        g_ui.apply(g_remote.lastAction());
    }

    g_ui.refresh(g_remote, now);
    delay(1);
}
