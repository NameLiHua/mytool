#include "fuzzy.h"
#include "pinyin_data.h"

PinyinFields BuildPinyinFields(const std::wstring& text)
{
    PinyinFields fields;
    fields.full.reserve(text.size() * 4);
    fields.initials.reserve(text.size());
    for (wchar_t ch : text)
    {
        if (IsCjk(ch))
        {
            const char* py = PinyinForChar((unsigned int)ch);
            if (py && *py)
            {
                char first = py[0];
                fields.initials.push_back((wchar_t)towlower((wchar_t)first));
                for (const char* p = py; *p; p++)
                    fields.full.push_back((wchar_t)towlower((wchar_t)(unsigned char)*p));
            }
        }
        else if (!iswspace(ch))
        {
            wchar_t low = (wchar_t)towlower(ch);
            fields.full.push_back(low);
            fields.initials.push_back(low);
        }
    }
    return fields;
}

static int FindIgnoreCase(const std::wstring& hay, const std::wstring& needle)
{
    if (needle.empty()) return 0;
    if (needle.size() > hay.size()) return -1;
    size_t limit = hay.size() - needle.size();
    for (size_t i = 0; i <= limit; i++)
    {
        size_t j = 0;
        while (j < needle.size() && towlower(hay[i + j]) == towlower(needle[j])) j++;
        if (j == needle.size()) return (int)i;
    }
    return -1;
}

static bool ContainsIgnoreCase(const std::wstring& hay, const std::wstring& needle)
{
    return FindIgnoreCase(hay, needle) >= 0;
}

static bool StartsWithIgnoreCaseLocal(const std::wstring& s, const std::wstring& prefix)
{
    if (prefix.size() > s.size()) return false;
    for (size_t i = 0; i < prefix.size(); i++)
        if (towlower(s[i]) != towlower(prefix[i])) return false;
    return true;
}

static bool IsBoundary(const std::wstring& s, int i)
{
    return i == 0 || !IsLetterOrDigitW(s[i - 1]);
}

static int SubsequenceScore(const std::wstring& haystack, const std::wstring& query)
{
    // 1) contiguous substring
    int idx = FindIgnoreCase(haystack, query);
    if (idx >= 0)
    {
        int score = 800 - std::min(idx, 50) * 4;
        if (idx == 0) score += 300;
        else if (IsBoundary(haystack, idx)) score += 150;
        score -= std::min((int)haystack.size() - (int)query.size(), 40) * 2;
        return score;
    }

    // 2) sparse subsequence
    size_t h = 0, q = 0;
    int score2 = 300, lastHit = -1, boundaries = 0;
    while (h < haystack.size() && q < query.size())
    {
        if (towlower(haystack[h]) == towlower(query[q]))
        {
            if (lastHit >= 0) score2 -= std::min((int)(h - (size_t)lastHit - 1), 10) * 8;
            if (IsBoundary(haystack, (int)h)) { score2 += 40; boundaries++; }
            if (h == 0) score2 += 100;
            lastHit = (int)h;
            q++;
        }
        h++;
    }
    if (q < query.size()) return 0;
    return score2;
}

int FuzzyScore(const std::wstring& haystack, const std::wstring& query)
{
    if (query.empty()) return 1;
    if (haystack.empty()) return 0;
    return SubsequenceScore(haystack, query);
}

int FuzzyScoreApp(const std::wstring& name, const std::wstring& fullPinyin,
                  const std::wstring& initials, const std::wstring& query)
{
    int best = FuzzyScore(name, query);
    if (!fullPinyin.empty())
    {
        int s = FuzzyScore(fullPinyin, query);
        if (s > 0) best = std::max(best, (int)(s * 0.85));
    }
    if (!initials.empty() && query.size() > 1)
    {
        if (StartsWithIgnoreCaseLocal(initials, query))
            best = std::max(best, (int)(600 * 0.85));
        else if (ContainsIgnoreCase(initials, query))
            best = std::max(best, (int)(300 * 0.85));
    }
    return best;
}