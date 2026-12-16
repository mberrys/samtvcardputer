#pragma once
#include <stdint.h>
#include <string>
#include "actions.h"

class Input;
class Remote;
class Ui;

// Line-based USB-serial console for development and automated tests:
//   ping | info | help | keys
//   keylog <on|off>      log physical keyboard state changes ("HW ..." lines)
//   tap <combo>          e.g. tap w · tap fn+1 · tap space
//   hold <combo> <ms>    e.g. hold = 900
//   page <0..2>
//   shot                 screenshot in RLE text (see tools/readshot.py)
class DebugConsole {
public:
    void begin(Input* input, Ui* ui, Remote* remote);
    void poll(uint32_t now);
    void printInfo();

private:
    void handle(const std::string& line, uint32_t now);

    Input* input_   = nullptr;
    Ui* ui_         = nullptr;
    Remote* remote_ = nullptr;
    std::string line_;
};
