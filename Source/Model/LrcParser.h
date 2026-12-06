#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace studiolyric
{

enum class SingerGroup : int
{
    None = 0,
    Lead = 1,
    Chorus = 2,
    Male = 3,
    Female = 4
};

inline juce::String singerGroupDisplayName(SingerGroup g)
{
    switch (g)
    {
        case SingerGroup::Lead:   return juce::String::fromUTF8("主唱");
        case SingerGroup::Chorus: return juce::String::fromUTF8("合唱");
        case SingerGroup::Male:   return juce::String::fromUTF8("男声");
        case SingerGroup::Female: return juce::String::fromUTF8("女声");
        case SingerGroup::None:
        default:                  return {};
    }
}

inline juce::String singerGroupToTag(SingerGroup g)
{
    switch (g)
    {
        case SingerGroup::Lead:   return "lead";
        case SingerGroup::Chorus: return "chorus";
        case SingerGroup::Male:   return "male";
        case SingerGroup::Female: return "female";
        case SingerGroup::None:
        default:                  return {};
    }
}

inline SingerGroup singerGroupFromTag(const juce::String& raw)
{
    const auto t = raw.trim().toLowerCase();
    if (t == "lead" || t == juce::String::fromUTF8("主唱"))
        return SingerGroup::Lead;
    if (t == "chorus" || t == juce::String::fromUTF8("合唱") || t == juce::String::fromUTF8("和声"))
        return SingerGroup::Chorus;
    if (t == "male" || t == juce::String::fromUTF8("男声") || t == juce::String::fromUTF8("男"))
        return SingerGroup::Male;
    if (t == "female" || t == juce::String::fromUTF8("女声") || t == juce::String::fromUTF8("女"))
        return SingerGroup::Female;
    return SingerGroup::None;
}

struct WordSpan
{
    double startSeconds = 0.0;
    double endSeconds = 0.0;
    juce::String text;
};

struct LyricLine
{
    double timeSeconds = 0.0;
    double endSeconds = -1.0;      // 可选显式结束时间（SRT 字幕或空行休止符使用，<0 表示自动推算）
    juce::String text;
    std::vector<WordSpan> words;   // 非空时启用逐字精确扫色
    SingerGroup group = SingerGroup::None;
    juce::String section;          // 段落标签（如 主歌 A / 副歌 / 桥段）
    juce::String vocalNote;        // 唱法/呼吸批注（如 气声 / 渐强 / 高八度）

    bool hasWordTiming() const noexcept { return !words.empty(); }
};

struct LrcMetadata
{
    juce::String title;
    juce::String artist;
    juce::String album;
};

struct LrcDocument
{
    LrcMetadata metadata;
    juce::String sourceFileName;
    juce::String detectedFormat; // "逐字 LRC" / "YRC" / "标准 LRC"
    std::vector<LyricLine> lines;

    bool isEmpty() const noexcept { return lines.empty(); }

    bool hasAnyWordTiming() const noexcept
    {
        for (const auto& l : lines)
            if (l.hasWordTiming())
                return true;
        return false;
    }
};

struct WordProgressResult
{
    bool usedWordTiming = false;
    int activeWordIndex = -1;     // 当前正在唱的字索引（-1 表示未开始，>= words.size() 表示整行已唱完）
    double activeWordFraction = 0.0;
    double normalizedCharProgress = 0.0; // 按字符位置归一化的总进度 [0, 1]
};

struct LyricPlaybackState
{
    int currentIndex = -1;          // 当前正在演唱或刚唱完的歌词行索引（-1 表示第一句尚未开始）
    int nextSingableIndex = -1;     // 下一句有效非空歌词索引
    double lineProgress = 0.0;      // 行级扫色进度 [0.0, 1.0]
    double currentLineEndSec = 0.0; // 当前行有效结束时间（供逐字进度兜底）
    bool isPreCount = false;        // 是否处于第一句开唱前提示阶段
    bool isInterlude = false;       // 是否处于两句间隔超过 5 秒的间奏阶段
    bool isFinished = false;        // 是否所有歌词已唱完
    double countdownSeconds = 0.0;  // 距离下一句（或第一句）开唱的剩余秒数
    double interludeTotalSec = 0.0; // 当前前奏/间奏总时长
};

class LrcParser
{
public:
    static constexpr double kInterludeThresholdSeconds = 5.0;

    // 自动识别 UTF-8（含 BOM）与中文 GB18030/GBK 兜底转码
    static juce::String decodeBytesWithFallback(const void* data, size_t sizeBytes);

    // 兼容解析标准 LRC、逐字增强 LRC（<mm:ss.xx> / 行内 [mm:ss.xx]）、YRC 及 StudioLyric 扩展分组批注
    static LrcDocument parse(const juce::String& lrcText, const juce::String& fileName = {});

    // 序列化为标准 UTF-8 LRC（无损保留逐字时间、段落、歌手分组与声乐批注）
    static juce::String serialize(const LrcDocument& doc);

    // 序列化为标准 UTF-8 SubRip (.srt) 字幕格式
    static juce::String serializeSrt(const LrcDocument& doc);

    // 解析 SRT 时间码（如 00:01:12,340 或 00:01:12.340）
    static bool parseSrtTimestamp(const juce::String& text, double& outSeconds);

    // 格式化秒数为 SRT 时间码 hh:mm:ss,mmm
    static juce::String formatSrtTimestamp(double seconds);

    // 解析单个时间戳字符串（支持 mm:ss.xx / mm:ss.xxx / mm:ss:xx / mm:ss）
    static bool parseTimestamp(const juce::String& text, double& outSeconds);

    // 格式化秒数为标准时间戳 mm:ss.xxx 或 mm:ss.xx
    static juce::String formatTimestamp(double seconds, bool threeDigitMillis = true);

    // 按时间戳升序稳定排序
    static void sortLines(std::vector<LyricLine>& lines);

    // 计算播放状态（当前句、行级扫色进度、开唱/间奏倒计时）
    static LyricPlaybackState evaluatePlayback(const std::vector<LyricLine>& lines, double effectiveTimeSeconds);

    // 计算单行的逐字精确进度（含字内平滑插值）
    static WordProgressResult evaluateWordProgress(const LyricLine& line, double effectiveTimeSeconds, double fallbackLineEndSec);
};

} // namespace studiolyric
