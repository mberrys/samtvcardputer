#include "debug_console.h"

#include <M5Cardputer.h>

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "input.h"
#include "keymap.h"
#include "log.h"
#include "remote.h"
#include "samsung_ir.h"
#include "ui.h"

// ---------------------------------------------------------------------------
// logf: single-line serial log, silent when no USB host is attached
// ---------------------------------------------------------------------------

void logf(const char* fmt, ...) {
    if (!Serial) return;
    char buf[192];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    Serial.println(buf);
}

// ---------------------------------------------------------------------------
// DebugConsole
// ---------------------------------------------------------------------------

namespace {

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t");
    if (a == std::string::npos) return std::string();
    size_t b = s.find_last_not_of(" \t");
    return s.substr(a, b - a + 1);
}

std::string lower(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

const char* keyName(uint8_t k) {
    switch (k) {
        case key::Space: return "space";
        case key::Enter: return "enter";
        case key::Tab: return "tab";
        case key::Backspace: return "bsp";
        default: break;
    }
    static char buf[2] = {0, 0};
    buf[0] = (char)k;
    return buf;
}

}  // namespace

void DebugConsole::begin(Input* input, Ui* ui, Remote* remote) {
    input_   = input;
    ui_      = ui;
    remote_  = remote;
    line_.reserve(96);
}

void DebugConsole::poll(uint32_t now) {
    while (Serial.available() > 0) {
        int ch = Serial.read();
        if (ch < 0) break;
        if (ch == '\r' || ch == '\n') {
            if (!line_.empty()) {
                handle(line_, now);
                line_.clear();
            }
        } else if (line_.size() < 120) {
            line_.push_back((char)ch);
        }
    }
}

void DebugConsole::printInfo() {
    logf("INFO %s %s page=%u battery=%d charging=%d tx=%lu bindings=%u display=%dx%d frames=%lu",
         app::kName, app::kVersion, ui_ ? ui_->page() : 0, (int)M5Cardputer.Power.getBatteryLevel(),
         (int)M5Cardputer.Power.isCharging(), (unsigned long)(remote_ ? remote_->txCount() : 0),
         (unsigned)keymap::bindingCount(), (int)M5Cardputer.Display.width(),
         (int)M5Cardputer.Display.height(), (unsigned long)(ui_ ? ui_->frames() : 0));
}

void DebugConsole::handle(const std::string& rawLine, uint32_t now) {
    std::string s = trim(rawLine);
    if (s.empty()) return;

    size_t sp  = s.find_first_of(" \t");
    std::string cmd = lower(sp == std::string::npos ? s : s.substr(0, sp));
    std::string arg = sp == std::string::npos ? std::string() : trim(s.substr(sp + 1));

    if (cmd == "ping") {
        logf("PONG");
    } else if (cmd == "info") {
        printInfo();
    } else if (cmd == "help") {
        logf("CMDS ping info help keys keylog <on|off> tap <combo> hold <combo> <ms> page <0-2> shot");
    } else if (cmd == "keylog") {
        bool on = lower(arg) != "off" && arg != "0";
        if (input_) input_->setHwLog(on);
        logf("ACK keylog %s", on ? "on" : "off");
    } else if (cmd == "tap") {
        if (input_ && !arg.empty() && input_->tap(arg.c_str(), now)) {
            logf("ACK tap %s", arg.c_str());
        } else {
            logf("ERR tap");
        }
    } else if (cmd == "hold") {
        size_t sp2 = arg.find_first_of(" \t");
        std::string combo = sp2 == std::string::npos ? arg : arg.substr(0, sp2);
        uint32_t ms = sp2 == std::string::npos ? 800u : (uint32_t)strtoul(arg.c_str() + sp2 + 1, nullptr, 10);
        if (ms == 0) ms = 800;
        if (input_ && !combo.empty() && input_->hold(combo.c_str(), ms, now)) {
            logf("ACK hold %s %lu", combo.c_str(), (unsigned long)ms);
        } else {
            logf("ERR hold");
        }
    } else if (cmd == "page") {
        if (ui_) {
            int p = atoi(arg.c_str());
            ui_->setPage((uint8_t)(p < 0 ? 0 : p));
            logf("ACK page %d", ui_->page());
        }
    } else if (cmd == "shot") {
        if (ui_ && remote_) {
            ui_->forceRedraw();
            ui_->refresh(*remote_, millis());
            ui_->dumpRle(Serial);
        }
    } else if (cmd == "keys") {
        for (size_t i = 0; i < keymap::bindingCount(); ++i) {
            const keymap::KeyBinding& b = keymap::bindings()[i];
            const char* layer = b.layer == keymap::kLayerFn ? "fn+" : b.layer == keymap::kLayerOpt ? "opt+" : "";
            logf("MAP %s%s -> %s%s", layer, keyName(b.key), actionInfo(b.tap).name,
                 b.hold != Action::None ? (std::string(" [hold ") + actionInfo(b.hold).name + "]").c_str()
                                        : "");
        }
    } else {
        logf("ERR unknown command %s", cmd.c_str());
    }
}
