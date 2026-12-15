#pragma once

// Single-line serial log used by the controller and the debug console. Silent when
// no USB host is attached, so it never slows down key handling on battery.
void logf(const char* fmt, ...);
