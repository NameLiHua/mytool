using System.Collections.Concurrent;
using System.Reflection;

namespace MyLauncher.Services;

/// <summary>
/// 拼音提供器：反射加载 TinyPinyin.Net（可选依赖，包不存在时降级为 null）。
/// 每个汉字的转换结果做缓存，索引构建时总开销可忽略。
/// </summary>
internal static class PinyinProvider
{
    private static readonly ConcurrentDictionary<char, string?> CharCache = new();
    private static readonly MethodInfo? GetPinyinMethod = ResolveMethod();

    private static MethodInfo? ResolveMethod()
    {
        try
        {
            // TinyPinyin.Net：显式加载程序集（纯反射引用不会自动加载）。包名是 TinyPinyin.Net，程序集名是 TinyPinyin
            Assembly? asm = null;
            foreach (var asmName in new[] { "TinyPinyin", "TinyPinyin.Net" })
            {
                try { asm = Assembly.Load(asmName); break; } catch { }
            }
            asm ??= AppDomain.CurrentDomain.GetAssemblies()
                .FirstOrDefault(a => a.GetName().Name?.StartsWith("TinyPinyin") == true);
            if (asm is null) return null;

            Type? type = null;
            foreach (var name in new[] { "TinyPinyin.PinyinHelper", "PinyinHelper", "TinyPinyin.Pinyin", "Pinyin" })
            {
                type = asm.GetType(name, throwOnError: false);
                if (type is not null) break;
            }
            type ??= asm.GetTypes().FirstOrDefault(t => t.GetMethod("GetPinyin", [typeof(char)]) is not null);

            var method = type?.GetMethod("GetPinyin", [typeof(char)]);
            if (method is not null)
                System.Diagnostics.Debug.WriteLine($"PinyinProvider: using {type!.FullName}.{method.Name}");
            return method;
        }
        catch
        {
            return null;
        }
    }

    public static bool Available => GetPinyinMethod is not null;

    /// <summary>返回单个字符的拼音（小写、无声调）；非汉字或不可用时返回 null。</summary>
    public static string? GetPinyin(char c)
    {
        if (!Available) return null;
        if (c < 0x4E00 || c > 0x9FFF) return null; // 仅处理 CJK 基本区
        return CharCache.GetOrAdd(c, static ch =>
        {
            try
            {
                var result = GetPinyinMethod!.Invoke(null, [ch]) as string;
                if (result is null) return null;
                result = result.Trim().ToLowerInvariant();
                if (result.Length == 0 || result == ch.ToString()) return null;
                // 防御：TinyPinyin 对多音字返回单个读音，普通字符返回字母
                return result.All(char.IsLetter) ? result : null;
            }
            catch
            {
                return null;
            }
        });
    }
}

/// <summary>子序列模糊匹配打分：前缀 > 词边界 > 稀疏子序列。</summary>
internal static class Fuzzy
{
    /// <summary>
    /// query 是否模糊命中 haystack；返回分数（0 = 未命中，越大越好）。
    /// </summary>
    public static int Score(string haystack, string query)
    {
        if (query.Length == 0) return 1; // 空查询视为全部命中，排序列表自行决定
        if (haystack.Length == 0) return 0;

        int direct = SubsequenceScore(haystack, query);
        return direct;
    }

    /// <summary>对（名称, 全拼, 首拼）三个字段取最高分；拼音命中打 0.85 折，让原名命中优先。</summary>
    public static int ScoreApp(string name, string? fullPinyin, string? initials, string query)
    {
        int best = Score(name, query);
        if (fullPinyin is not null)
        {
            int s = Score(fullPinyin, query);
            if (s > 0) best = Math.Max(best, (int)(s * 0.85));
        }
        if (initials is not null && query.Length > 1)
        {
            // 首拼只对"全是字母的短查询"参与，且要求完整首拼命中
            if (initials.StartsWith(query, StringComparison.OrdinalIgnoreCase))
                best = Math.Max(best, (int)(600 * 0.85));
            else if (initials.Contains(query, StringComparison.OrdinalIgnoreCase))
                best = Math.Max(best, (int)(300 * 0.85));
        }
        return best;
    }

    private static int SubsequenceScore(string haystack, string query)
    {
        // 1) 连续包含
        int idx = haystack.IndexOf(query, StringComparison.OrdinalIgnoreCase);
        if (idx >= 0)
        {
            int score = 800 - Math.Min(idx, 50) * 4;
            if (idx == 0) score += 300; // 前缀
            else if (IsBoundary(haystack, idx)) score += 150;
            score -= Math.Min(haystack.Length - query.Length, 40) * 2; // 越短越精确
            return score;
        }

        // 2) 稀疏子序列
        int h = 0, q = 0, score2 = 300, lastHit = -1, boundaries = 0;
        while (h < haystack.Length && q < query.Length)
        {
            if (char.ToLowerInvariant(haystack[h]) == char.ToLowerInvariant(query[q]))
            {
                if (lastHit >= 0) score2 -= Math.Min(h - lastHit - 1, 10) * 8; // 间隔惩罚
                if (IsBoundary(haystack, h)) { score2 += 40; boundaries++; }
                if (h == 0) score2 += 100;
                lastHit = h;
                q++;
            }
            h++;
        }
        if (q < query.Length) return 0; // 不是子序列
        return score2;
    }

    private static bool IsBoundary(string s, int i) =>
        i == 0 || !char.IsLetterOrDigit(s[i - 1]);
}
