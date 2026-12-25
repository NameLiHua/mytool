#include "config.h"

#include <map>
#include <memory>

// ---------------- JSON helpers ----------------

static void SkipWs(const std::string& s, size_t& i)
{
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
}

static void AppendUtf8(std::string& out, unsigned int cp)
{
    if (cp <= 0x7F) out.push_back((char)cp);
    else if (cp <= 0x7FF)
    {
        out.push_back((char)(0xC0 | (cp >> 6)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
    else if (cp <= 0xFFFF)
    {
        out.push_back((char)(0xE0 | (cp >> 12)));
        out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
    else
    {
        out.push_back((char)(0xF0 | (cp >> 18)));
        out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
}

static int HexVal(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool ParseJsonStringAt(const std::string& s, size_t& i, std::string& out)
{
    if (i >= s.size() || s[i] != '"') return false;
    i++;
    out.clear();
    while (i < s.size())
    {
        char c = s[i++];
        if (c == '"') return true;
        if (c == '\\')
        {
            if (i >= s.size()) return false;
            char e = s[i++];
            switch (e)
            {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u':
                {
                    if (i + 4 > s.size()) return false;
                    unsigned int cp = 0;
                    for (int k = 0; k < 4; k++)
                    {
                        int h = HexVal(s[i + k]);
                        if (h < 0) return false;
                        cp = (cp << 4) | (unsigned int)h;
                    }
                    i += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u')
                    {
                        unsigned int lo = 0;
                        bool ok = true;
                        for (int k = 0; k < 4; k++)
                        {
                            int h = HexVal(s[i + 2 + k]);
                            if (h < 0) { ok = false; break; }
                            lo = (lo << 4) | (unsigned int)h;
                        }
                        if (ok && lo >= 0xDC00 && lo <= 0xDFFF)
                        {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                            i += 6;
                        }
                    }
                    AppendUtf8(out, cp);
                    break;
                }
                default: return false;
            }
        }
        else
        {
            out.push_back(c);
        }
    }
    return false;
}

static bool ParseJsonScalarAt(const std::string& s, size_t& i, JsonScalar& v)
{
    SkipWs(s, i);
    if (i >= s.size()) return false;
    if (s[i] == '"')
    {
        std::string raw;
        if (!ParseJsonStringAt(s, i, raw)) return false;
        v.type = 1;
        v.str = Utf8ToWide(raw);
        return true;
    }
    if (s.compare(i, 4, "true") == 0) { v.type = 3; v.boolean = true; i += 4; return true; }
    if (s.compare(i, 5, "false") == 0) { v.type = 3; v.boolean = false; i += 5; return true; }
    size_t start = i;
    if (s[i] == '-') i++;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') i++;
    if (i == start) return false;
    v.type = 2;
    v.num = _strtoi64(s.substr(start, i - start).c_str(), nullptr, 10);
    return true;
}

bool ParseFlatJsonObject(const std::string& text, std::vector<std::pair<std::string, JsonScalar>>& out)
{
    out.clear();
    size_t i = 0;
    SkipWs(text, i);
    if (i >= text.size() || text[i] != '{') return false;
    i++;
    for (;;)
    {
        SkipWs(text, i);
        if (i >= text.size()) return false;
        if (text[i] == '}') { i++; return true; }
        std::string key;
        if (!ParseJsonStringAt(text, i, key)) return false;
        SkipWs(text, i);
        if (i >= text.size() || text[i] != ':') return false;
        i++;
        JsonScalar val;
        if (!ParseJsonScalarAt(text, i, val)) return false;
        out.emplace_back(key, val);
        SkipWs(text, i);
        if (i < text.size() && text[i] == ',') { i++; continue; }
        if (i < text.size() && text[i] == '}') { i++; return true; }
        return false;
    }
}

std::string JsonEscapeUtf8(const std::string& utf8)
{
    std::string out;
    out.reserve(utf8.size() + 8);
    for (unsigned char c : utf8)
    {
        switch (c)
        {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20)
                {
                    char buf[8];
                    sprintf_s(buf, "\\u%04X", (unsigned int)c);
                    out += buf;
                }
                else out.push_back((char)c);
                break;
        }
    }
    return out;
}

// ---------------- AppConfig ----------------

static std::wstring ConfigFilePath()
{
    return ConfigDir() + L"\\config.json";
}

static const JsonScalar* FindKey(const std::vector<std::pair<std::string, JsonScalar>>& obj, const char* key)
{
    for (const auto& kv : obj)
        if (kv.first == key) return &kv.second;
    return nullptr;
}

AppConfig AppConfig::Load()
{
    AppConfig cfg;
    std::string text;
    if (!ReadFileUtf8(ConfigFilePath(), text)) return cfg;
    std::vector<std::pair<std::string, JsonScalar>> obj;
    if (!ParseFlatJsonObject(text, obj)) return cfg;
    if (const JsonScalar* v = FindKey(obj, "Hotkey"))
        if (v->type == 1 && !v->str.empty()) cfg.hotkey = v->str;
    if (const JsonScalar* v = FindKey(obj, "MaxRows"))
        if (v->type == 2) cfg.maxRows = (int)v->num;
    if (const JsonScalar* v = FindKey(obj, "Autostart"))
        if (v->type == 3) cfg.autostart = v->boolean;
    if (const JsonScalar* v = FindKey(obj, "Theme"))
        if (v->type == 1) cfg.theme = v->str;

    if (cfg.maxRows < 4) cfg.maxRows = 4;
    if (cfg.maxRows > 12) cfg.maxRows = 12;
    if (!EqualsI(cfg.theme, L"light") && !EqualsI(cfg.theme, L"dark")) cfg.theme = L"dark";
    if (!EqualsI(cfg.theme, L"light")) cfg.theme = L"dark";
    ParsedHotkey hk;
    if (!ParseHotkeyText(cfg.hotkey, hk)) cfg.hotkey = L"Alt+Q";
    return cfg;
}

bool AppConfig::Save() const
{
    std::string dir = WideToUtf8(ConfigDir());
    EnsureDirectory(ConfigDir());
    std::string out;
    out += "{\n";
    out += "  \"Hotkey\": \"" + JsonEscapeUtf8(WideToUtf8(hotkey)) + "\",\n";
    out += "  \"MaxRows\": " + std::to_string(maxRows) + ",\n";
    out += "  \"Autostart\": " + std::string(autostart ? "true" : "false") + ",\n";
    out += "  \"Theme\": \"" + JsonEscapeUtf8(WideToUtf8(theme)) + "\"\n";
    out += "}\n";
    return WriteFileUtf8(ConfigFilePath(), out);
}

static const wchar_t* RunKeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* RunValueName = L"MyLauncher";

bool AppConfig::GetAutostart()
{
    wchar_t buf[1024];
    DWORD size = sizeof(buf);
    LSTATUS st = RegGetValueW(HKEY_CURRENT_USER, RunKeyPath, RunValueName, RRF_RT_REG_SZ, nullptr, buf, &size);
    if (st != ERROR_SUCCESS) return false;
    return StrStrIW(buf, L"MyLauncher.exe") != nullptr;
}

void AppConfig::SetAutostart(bool enabled)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RunKeyPath, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    if (enabled)
    {
        std::wstring exe = L"\"" + GetExePath() + L"\" --autostart";
        RegSetValueExW(key, RunValueName, 0, REG_SZ, (const BYTE*)exe.c_str(), (DWORD)((exe.size() + 1) * sizeof(wchar_t)));
    }
    else
    {
        RegDeleteValueW(key, RunValueName);
    }
    RegCloseKey(key);
}

// ---------------- UsageStore ----------------

UsageStore& UsageStore::Instance()
{
    static UsageStore instance;
    return instance;
}

UsageStore::UsageStore()
{
    Load();
}

void UsageStore::Load()
{
    std::lock_guard<std::mutex> lock(_mutex);
    _items.clear();
    _loaded = true;
    std::string text;
    if (!ReadFileUtf8(ConfigDir() + L"\\usage.json", text)) return;
    std::vector<std::pair<std::string, JsonScalar>> obj;
    if (!ParseFlatJsonObject(text, obj)) return;
    for (auto& kv : obj)
    {
        if (kv.second.type == 2 && kv.second.num > 0)
            _items.emplace_back(Utf8ToWide(kv.first), (int)kv.second.num);
    }
}

void UsageStore::SaveLocked()
{
    EnsureDirectory(ConfigDir());
    std::string out = "{";
    bool first = true;
    for (const auto& kv : _items)
    {
        if (kv.second <= 0) continue;
        if (!first) out += ",";
        first = false;
        out += "\"" + JsonEscapeUtf8(WideToUtf8(kv.first)) + "\":" + std::to_string(kv.second);
    }
    out += "}";
    WriteFileUtf8(ConfigDir() + L"\\usage.json", out);
}

int UsageStore::GetCount(const std::wstring& key)
{
    std::lock_guard<std::mutex> lock(_mutex);
    for (const auto& kv : _items)
        if (EqualsI(kv.first, key)) return kv.second;
    return 0;
}

void UsageStore::Bump(const std::wstring& key)
{
    std::lock_guard<std::mutex> lock(_mutex);
    for (auto& kv : _items)
    {
        if (EqualsI(kv.first, key))
        {
            kv.second++;
            SaveLocked();
            return;
        }
    }
    _items.emplace_back(key, 1);
    SaveLocked();
}