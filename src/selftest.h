#pragma once

#include "common.h"

// Headless self-test used for acceptance verification. Writes a UTF-8 report to outPath.
// Returns 0 when all checks pass.
int RunSelfTest(const std::wstring& outPath);