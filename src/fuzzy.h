#pragma once

#include "common.h"

struct PinyinFields
{
    std::wstring full;
    std::wstring initials;
};

PinyinFields BuildPinyinFields(const std::wstring& text);

// Subsequence fuzzy score. Returns 0 on miss, larger is better. Empty query => 1.
int FuzzyScore(const std::wstring& haystack, const std::wstring& query);

// App-style score: name + full pinyin (0.85x) + initials.
int FuzzyScoreApp(const std::wstring& name, const std::wstring& fullPinyin,
                  const std::wstring& initials, const std::wstring& query);