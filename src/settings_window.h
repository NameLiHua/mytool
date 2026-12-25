#pragma once

#include "common.h"
#include "config.h"

// Modal settings window. Returns true and fills outConfig when the user saves.
bool ShowSettingsWindow(HINSTANCE hInst, HWND owner, const AppConfig& current, AppConfig& outConfig);