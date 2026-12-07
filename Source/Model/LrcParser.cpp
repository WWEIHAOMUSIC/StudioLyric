#include "LrcParser.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

#if JUCE_MAC
#include <CoreFoundation/CoreFoundation.h>
#elif JUCE_WINDOWS
#include <windows.h>
#endif

namespace studiolyric
{

namespace
{

double estimateNaturalSingDuration(const juce::String& text)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty())
        return 0.0;

    const int charCount = trimmed.length();
    return std::clamp(static_cast<double>(charCount) * 0.30, 2.2, 5.5);
}

int findNextNonEmptyLine(const std::vector<LyricLine>& lines, int startIndex)
{
    for (int i = std::max(0, startIndex); i < static_cast<int>(lines.size()); ++i)
    {
        const auto& l = lines[static_cast<size_t>(i)];
        if (l.hasTimestamp && l.timeSeconds >= 0.0 && l.text.trim().isNotEmpty())
            return i;
    }
    return -1;
}

bool tryParseSectionHeaderLine(const juce::String& rawLine, juce::String& outSectionName)
{
    auto s = rawLine.trim();
    if (s.isEmpty() || s.length() > 24)
        return false;

    // 剥离外层括号与末尾冒号
    auto stripWrapper = [](juce::String t) {
        t = t.trim();
        const char* pairs[][2] = { { "[", "]" }, { "(", ")" }, { "【", "】" }, { "（", "）" } };
        for (const auto& p : pairs)
        {
            const auto open = juce::String::fromUTF8(p[0]);
            const auto close = juce::String::fromUTF8(p[1]);
            if (t.startsWith(open) && t.endsWith(close) && t.length() > open.length() + close.length())
                t = t.substring(open.length(), t.length() - close.length()).trim();
        }
        while (t.endsWith(":") || t.endsWith(juce::String::fromUTF8("：")))
            t = t.dropLastCharacters(1).trim();
        return t;
    };

    const auto cleaned = stripWrapper(s);
    if (cleaned.isEmpty() || cleaned.length() > 16)
        return false;

    const auto lower = cleaned.toLowerCase();
    const char* keywords[] = {
        "主歌", "副歌", "桥段", "前奏", "间奏", "尾声", "过渡", "导歌", "尾奏", "说唱", "高潮",
        "verse", "chorus", "pre-chorus", "prechorus", "bridge", "intro", "outro", "interlude", "hook", "rap", "solo"
    };

    for (const char* kw : keywords)
    {
        const auto k = juce::String::fromUTF8(kw);
        if (lower == k || lower.startsWith(k + " ") || lower.startsWith(k + "1") || lower.startsWith(k + "2")
            || lower.startsWith(k + "3") || lower.startsWith(k + "a") || lower.startsWith(k + "b")
            || lower.startsWith(k + "c") || lower.startsWith(k + "-"))
        {
            outSectionName = cleaned;
            return true;
        }
    }
    return false;
}

bool tryStripLeadingSingerPrefix(juce::String& text, SingerGroup& outGroup)
{
    struct PrefixMap
    {
        const char* prefix;
        SingerGroup group;
    };

    const PrefixMap maps[] = {
        { "主唱：", SingerGroup::Lead }, { "主唱:", SingerGroup::Lead }, { "Lead:", SingerGroup::Lead },
        { "合唱：", SingerGroup::Chorus }, { "合唱:", SingerGroup::Chorus }, { "合：", SingerGroup::Chorus },
        { "合:", SingerGroup::Chorus }, { "和声：", SingerGroup::Chorus }, { "Chorus:", SingerGroup::Chorus },
        { "男声：", SingerGroup::Male }, { "男声:", SingerGroup::Male }, { "男：", SingerGroup::Male }, { "男:", SingerGroup::Male },
        { "女声：", SingerGroup::Female }, { "女声:", SingerGroup::Female }, { "女：", SingerGroup::Female }, { "女:", SingerGroup::Female }
    };

    const auto trimmed = text.trimStart();
    for (const auto& m : maps)
    {
        const auto p = juce::String::fromUTF8(m.prefix);
        if (trimmed.startsWithIgnoreCase(p))
        {
            outGroup = m.group;
            text = trimmed.substring(p.length()).trimStart();
            return true;
        }
    }
    return false;
}

juce::String stripLeadingLineNumber(const juce::String& line)
{
    auto t = line.trimStart();
    int i = 0;
    while (i < t.length() && juce::CharacterFunctions::isDigit(t[i]))
        ++i;

    if (i > 0 && i <= 3 && i < t.length())
    {
        const auto rest = t.substring(i);
        if (rest.startsWith(".") || rest.startsWith(")") || rest.startsWith(juce::String::fromUTF8("、"))
            || rest.startsWith(juce::String::fromUTF8("．")))
        {
            const int skip = rest.startsWith(juce::String::fromUTF8("、"))
                ? juce::String::fromUTF8("、").length()
                : (rest.startsWith(juce::String::fromUTF8("．")) ? juce::String::fromUTF8("．").length() : 1);
            return rest.substring(skip).trimStart();
        }
    }
    return t;
}

juce::String extractTrailingNote(juce::String& text)
{
    const char* pairs[][2] = { { "（", "）" }, { "(", ")" }, { "【", "】" } };
    for (const auto& p : pairs)
    {
        const auto open = juce::String::fromUTF8(p[0]);
        const auto close = juce::String::fromUTF8(p[1]);
        if (text.endsWith(close))
        {
            const int openIdx = text.lastIndexOf(open);
            if (openIdx > 0)
            {
                const auto candidate = text.substring(openIdx + open.length(), text.length() - close.length()).trim();
                if (candidate.isNotEmpty() && candidate.length() <= 14)
                {
                    text = text.substring(0, openIdx).trimEnd();
                    return candidate;
                }
            }
        }
    }
    return {};
}

juce::StringArray splitLongLyricLine(const juce::String& line, int maxChars)
{
    juce::StringArray out;
    auto remaining = line.trim();
    if (remaining.length() <= maxChars)
    {
        if (remaining.isNotEmpty())
            out.add(remaining);
        return out;
    }

    const juce::String splitMarks = juce::String::fromUTF8("，。；！？、,; ");
    while (remaining.length() > maxChars)
    {
        int bestSplit = -1;
        const int searchStart = std::max(4, maxChars / 2);
        const int searchEnd = std::min(remaining.length() - 1, maxChars + 3);

        for (int i = searchEnd; i >= searchStart; --i)
        {
            if (splitMarks.containsChar(remaining[i]))
            {
                bestSplit = i;
                break;
            }
        }

        if (bestSplit < 0)
            bestSplit = maxChars;

        const auto part = remaining.substring(0, bestSplit).trim();
        if (part.isNotEmpty())
            out.add(part);

        const int nextStart = splitMarks.containsChar(remaining[bestSplit]) ? (bestSplit + 1) : bestSplit;
        remaining = remaining.substring(nextStart).trim();
    }

    if (remaining.isNotEmpty())
        out.add(remaining);

    return out;
}

// 解析行首扩展元标记：{sec:副歌}{grp:lead}{note:渐强}
juce::String extractStudioDirectives(const juce::String& input,
                                     juce::String& outSection,
                                     SingerGroup& outGroup,
                                     juce::String& outNote)
{
    auto remaining = input.trimStart();

    while (remaining.startsWithChar('{'))
    {
        const int closeBrace = remaining.indexOfChar('}');
        if (closeBrace < 0)
            break;

        const auto inner = remaining.substring(1, closeBrace).trim();
        const int colon = inner.indexOfChar(':');
        if (colon <= 0)
            break;

        const auto key = inner.substring(0, colon).trim().toLowerCase();
        const auto val = inner.substring(colon + 1).trim();

        if (key == "sec" || key == "section")
            outSection = val;
        else if (key == "grp" || key == "group" || key == "singer")
            outGroup = singerGroupFromTag(val);
        else if (key == "note" || key == "cue")
            outNote = val;
        else if (key == "end")
            ; // 预留由外层读取
        else
            break;

        remaining = remaining.substring(closeBrace + 1).trimStart();
    }

    return remaining;
}

// 解析增强逐字 LRC（<mm:ss.xx>字... 或 行内 [mm:ss.xx]字...）
bool parseEnhancedWordTags(const juce::String& content,
                           double lineStartSec,
                           juce::String& outPlainText,
                           std::vector<WordSpan>& outWords)
{
    // 优先检测尖括号增强 LRC: <00:12.00>今<00:12.35>天<00:12.80>
    const bool hasAngleTags = content.containsChar('<') && content.containsChar('>');
    const bool hasBracketTags = !hasAngleTags && content.containsChar('[') && content.containsChar(']');

    if (!hasAngleTags && !hasBracketTags)
        return false;

    const juce::juce_wchar openCh = hasAngleTags ? '<' : '[';
    const juce::juce_wchar closeCh = hasAngleTags ? '>' : ']';

    struct RawToken
    {
        double startSec = 0.0;
        juce::String text;
        bool isClosingMarker = false;
    };

    std::vector<RawToken> tokens;
    int pos = 0;
    double currentStart = lineStartSec;
    bool foundAnyValidTag = false;

    while (pos < content.length())
    {
        const int openPos = content.indexOfChar(pos, openCh);
        if (openPos < 0)
        {
            const auto tail = content.substring(pos);
            if (tail.isNotEmpty())
                tokens.push_back({ currentStart, tail, false });
            break;
        }

        const int closePos = content.indexOfChar(openPos + 1, closeCh);
        if (closePos < 0)
        {
            const auto tail = content.substring(pos);
            if (tail.isNotEmpty())
                tokens.push_back({ currentStart, tail, false });
            break;
        }

        const auto tagText = content.substring(openPos + 1, closePos);
        double parsedTime = 0.0;
        if (LrcParser::parseTimestamp(tagText, parsedTime))
        {
            foundAnyValidTag = true;
            if (openPos > pos)
            {
                const auto beforeText = content.substring(pos, openPos);
                if (beforeText.isNotEmpty())
                    tokens.push_back({ currentStart, beforeText, false });
            }
            currentStart = parsedTime;
            pos = closePos + 1;

            // 如果标签处于行尾，用作前一个字的精确结束时间戳
            if (pos >= content.length())
                tokens.push_back({ parsedTime, {}, true });
        }
        else
        {
            // 非时间戳标签当作普通字符继续扫描
            const auto literal = content.substring(pos, closePos + 1);
            tokens.push_back({ currentStart, literal, false });
            pos = closePos + 1;
        }
    }

    if (!foundAnyValidTag)
        return false;

    outWords.clear();
    outPlainText.clear();

    for (size_t i = 0; i < tokens.size(); ++i)
    {
        if (tokens[i].isClosingMarker)
            continue;

        WordSpan span;
        span.startSeconds = tokens[i].startSec;
        span.text = tokens[i].text;

        if (i + 1 < tokens.size())
            span.endSeconds = std::max(span.startSeconds + 0.02, tokens[i + 1].startSec);
        else
            span.endSeconds = span.startSeconds + std::max(0.25, static_cast<double>(span.text.length()) * 0.25);

        outPlainText << span.text;
        outWords.push_back(std::move(span));
    }

    outPlainText = outPlainText.trim();
    return !outWords.empty();
}

// 解析网易云 YRC 行: [startMs,durMs](wordStartMs,wordDurMs,0)今(wordStartMs2,wordDurMs2,0)天
bool parseYrcLine(const juce::String& line, LyricLine& outLine)
{
    if (!line.startsWithChar('['))
        return false;

    const int closeBracket = line.indexOfChar(']');
    if (closeBracket <= 1)
        return false;

    const auto header = line.substring(1, closeBracket);
    const int commaPos = header.indexOfChar(',');
    if (commaPos <= 0 || header.containsChar(':'))
        return false;

    const auto startStr = header.substring(0, commaPos).trim();
    const auto durStr = header.substring(commaPos + 1).trim();
    if (!startStr.containsOnly("0123456789") || !durStr.containsOnly("0123456789"))
        return false;

    const double lineStartSec = static_cast<double>(startStr.getLargeIntValue()) / 1000.0;
    const auto body = line.substring(closeBracket + 1);

    outLine = LyricLine {};
    outLine.timeSeconds = lineStartSec;

    int pos = 0;
    while (pos < body.length())
    {
        const int openParen = body.indexOfChar(pos, '(');
        if (openParen < 0)
            break;

        const int closeParen = body.indexOfChar(openParen + 1, ')');
        if (closeParen < 0)
            break;

        const auto meta = body.substring(openParen + 1, closeParen);
        juce::StringArray parts;
        parts.addTokens(meta, ",", "");

        if (parts.size() >= 2 && parts[0].trim().containsOnly("0123456789") && parts[1].trim().containsOnly("0123456789"))
        {
            const double wStart = static_cast<double>(parts[0].trim().getLargeIntValue()) / 1000.0;
            const double wDur = std::max(20.0, static_cast<double>(parts[1].trim().getLargeIntValue())) / 1000.0;

            const int nextParen = body.indexOfChar(closeParen + 1, '(');
            const auto wordText = (nextParen >= 0)
                ? body.substring(closeParen + 1, nextParen)
                : body.substring(closeParen + 1);

            if (wordText.isNotEmpty())
            {
                WordSpan span;
                span.startSeconds = wStart;
                span.endSeconds = wStart + wDur;
                span.text = wordText;
                outLine.text << wordText;
                outLine.words.push_back(std::move(span));
            }

            pos = (nextParen >= 0) ? nextParen : body.length();
        }
        else
        {
            pos = closeParen + 1;
        }
    }

    if (outLine.words.empty())
    {
        // 无逐字括号但符合 [startMs,durMs]Text 形式
        outLine.text = body.trim();
        return outLine.text.isNotEmpty();
    }

    outLine.text = outLine.text.trim();
    return true;
}

} // namespace

juce::String LrcParser::decodeBytesWithFallback(const void* data, size_t sizeBytes)
{
    if (data == nullptr || sizeBytes == 0)
        return {};

    const auto* bytes = static_cast<const unsigned char*>(data);
    size_t offset = 0;

    if (sizeBytes >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
        offset = 3;

    const auto* charPtr = reinterpret_cast<const char*>(bytes + offset);
    const auto remaining = static_cast<int>(sizeBytes - offset);

    if (remaining <= 0)
        return {};

    if (juce::CharPointer_UTF8::isValidString(charPtr, remaining))
        return juce::String::fromUTF8(charPtr, remaining);

#if JUCE_MAC
    const CFStringEncoding encodings[] = {
        kCFStringEncodingGB_18030_2000,
        kCFStringEncodingBig5,
        kCFStringEncodingISOLatin1
    };

    for (auto encoding : encodings)
    {
        if (CFStringRef cfStr = CFStringCreateWithBytes(
                kCFAllocatorDefault,
                bytes + offset,
                static_cast<CFIndex>(remaining),
                encoding,
                false))
        {
            const CFIndex maxUtf8Size = CFStringGetMaximumSizeForEncoding(CFStringGetLength(cfStr), kCFStringEncodingUTF8) + 1;
            std::vector<char> utf8Buffer(static_cast<size_t>(maxUtf8Size), '\0');
            if (CFStringGetCString(cfStr, utf8Buffer.data(), maxUtf8Size, kCFStringEncodingUTF8))
            {
                CFRelease(cfStr);
                return juce::String::fromUTF8(utf8Buffer.data());
            }
            CFRelease(cfStr);
        }
    }
#elif JUCE_WINDOWS
    const UINT codePages[] = { 936u, 54936u, 950u, 1252u };
    for (UINT cp : codePages)
    {
        const DWORD flags = (cp == 54936u) ? 0u : MB_ERR_INVALID_CHARS;
        const int wideLen = MultiByteToWideChar(cp, flags, charPtr, remaining, nullptr, 0);
        if (wideLen > 0)
        {
            std::wstring wideBuf(static_cast<size_t>(wideLen), L'\0');
            if (MultiByteToWideChar(cp, flags, charPtr, remaining, wideBuf.data(), wideLen) > 0)
            {
                if (wideBuf.find(static_cast<wchar_t>(0xFFFD)) == std::wstring::npos)
                    return juce::String(wideBuf.data(), static_cast<size_t>(wideLen));
            }
        }
    }
#endif

    return juce::String::createStringFromData(charPtr, remaining);
}

bool LrcParser::parseTimestamp(const juce::String& rawText, double& outSeconds)
{
    auto text = rawText.trim();
    if ((text.startsWithChar('[') && text.endsWithChar(']'))
        || (text.startsWithChar('<') && text.endsWithChar('>')))
    {
        text = text.substring(1, text.length() - 1).trim();
    }

    const int colonPos = text.indexOfChar(':');
    if (colonPos <= 0)
        return false;

    const auto minStr = text.substring(0, colonPos).trim();
    const auto restStr = text.substring(colonPos + 1).trim();

    if (minStr.isEmpty() || restStr.isEmpty())
        return false;

    for (auto c : minStr)
        if (!juce::CharacterFunctions::isDigit(c))
            return false;

    const int minutes = minStr.getIntValue();

    int fracSep = restStr.indexOfChar('.');
    if (fracSep < 0)
        fracSep = restStr.indexOfChar(':');

    juce::String secStr;
    juce::String fracStr;
    if (fracSep >= 0)
    {
        secStr = restStr.substring(0, fracSep).trim();
        fracStr = restStr.substring(fracSep + 1).trim();
    }
    else
    {
        secStr = restStr;
    }

    if (secStr.isEmpty())
        return false;

    for (auto c : secStr)
        if (!juce::CharacterFunctions::isDigit(c))
            return false;

    const int seconds = secStr.getIntValue();
    double fractional = 0.0;

    if (fracStr.isNotEmpty())
    {
        for (auto c : fracStr)
            if (!juce::CharacterFunctions::isDigit(c))
                return false;

        if (fracStr.length() == 1)
            fractional = fracStr.getIntValue() / 10.0;
        else if (fracStr.length() == 2)
            fractional = fracStr.getIntValue() / 100.0;
        else
            fractional = fracStr.substring(0, 3).getIntValue() / 1000.0;
    }

    outSeconds = static_cast<double>(minutes) * 60.0 + static_cast<double>(seconds) + fractional;
    return outSeconds >= 0.0;
}

juce::String LrcParser::formatTimestamp(double seconds, bool threeDigitMillis)
{
    const double clamped = std::max(0.0, seconds);
    const int totalMs = static_cast<int>(std::llround(clamped * 1000.0));
    const int mins = totalMs / 60000;
    const int secs = (totalMs % 60000) / 1000;
    const int ms = totalMs % 1000;

    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << mins << ":"
        << std::setfill('0') << std::setw(2) << secs << ".";

    if (threeDigitMillis)
        oss << std::setfill('0') << std::setw(3) << ms;
    else
        oss << std::setfill('0') << std::setw(2) << (ms / 10);

    return juce::String(oss.str());
}

bool LrcParser::parseSrtTimestamp(const juce::String& rawText, double& outSeconds)
{
    const auto text = rawText.trim();
    juce::StringArray colonParts;
    colonParts.addTokens(text, ":", "");
    if (colonParts.size() != 3)
        return false;

    const auto hourStr = colonParts[0].trim();
    const auto minStr = colonParts[1].trim();
    const auto secPart = colonParts[2].trim();

    if (hourStr.isEmpty() || minStr.isEmpty() || secPart.isEmpty())
        return false;
    if (!hourStr.containsOnly("0123456789") || !minStr.containsOnly("0123456789"))
        return false;

    int sep = secPart.indexOfChar(',');
    if (sep < 0)
        sep = secPart.indexOfChar('.');

    juce::String secStr = (sep >= 0) ? secPart.substring(0, sep).trim() : secPart;
    juce::String msStr = (sep >= 0) ? secPart.substring(sep + 1).trim() : juce::String();

    if (secStr.isEmpty() || !secStr.containsOnly("0123456789"))
        return false;

    double frac = 0.0;
    if (msStr.isNotEmpty())
    {
        if (!msStr.containsOnly("0123456789"))
            return false;
        if (msStr.length() == 1)
            frac = msStr.getIntValue() / 10.0;
        else if (msStr.length() == 2)
            frac = msStr.getIntValue() / 100.0;
        else
            frac = msStr.substring(0, 3).getIntValue() / 1000.0;
    }

    outSeconds = static_cast<double>(hourStr.getIntValue()) * 3600.0
               + static_cast<double>(minStr.getIntValue()) * 60.0
               + static_cast<double>(secStr.getIntValue())
               + frac;
    return outSeconds >= 0.0;
}

juce::String LrcParser::formatSrtTimestamp(double seconds)
{
    const double clamped = std::max(0.0, seconds);
    const int64_t totalMs = static_cast<int64_t>(std::llround(clamped * 1000.0));
    const int64_t hours = totalMs / 3600000;
    const int64_t mins = (totalMs % 3600000) / 60000;
    const int64_t secs = (totalMs % 60000) / 1000;
    const int64_t ms = totalMs % 1000;

    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << hours << ":"
        << std::setfill('0') << std::setw(2) << mins << ":"
        << std::setfill('0') << std::setw(2) << secs << ","
        << std::setfill('0') << std::setw(3) << ms;
    return juce::String(oss.str());
}

void LrcParser::sortLines(std::vector<LyricLine>& lines)
{
    // 若包含未打轴纯文本行（hasTimestamp == false），仅将已打轴行排在前面或保持原相对顺序，避免打乱未打点歌词顺序
    bool allTimed = true;
    for (const auto& l : lines)
    {
        if (!l.hasTimestamp)
        {
            allTimed = false;
            break;
        }
    }

    if (!allTimed)
        return;

    std::stable_sort(lines.begin(), lines.end(), [](const LyricLine& a, const LyricLine& b) {
        return a.timeSeconds < b.timeSeconds;
    });
}

LrcDocument LrcParser::parse(const juce::String& lrcText, const juce::String& fileName)
{
    LrcDocument doc;
    doc.sourceFileName = fileName;

    double embeddedOffsetMs = 0.0;
    bool sawYrc = false;
    bool sawEnhancedWord = false;
    juce::String pendingSection;

    juce::StringArray rawLines;
    rawLines.addLines(lrcText);

    // 自动识别标准 SubRip (.srt) 字幕格式（包含 "-->" 时间区间）
    if (lrcText.contains("-->"))
    {
        for (int i = 0; i < rawLines.size(); ++i)
        {
            const auto arrowLine = rawLines[i].trim();
            const int arrowPos = arrowLine.indexOf("-->");
            if (arrowPos <= 0)
                continue;

            double startSec = 0.0;
            double endSec = 0.0;
            if (!parseSrtTimestamp(arrowLine.substring(0, arrowPos), startSec)
                || !parseSrtTimestamp(arrowLine.substring(arrowPos + 3), endSec))
            {
                continue;
            }

            juce::StringArray textParts;
            int j = i + 1;
            while (j < rawLines.size())
            {
                const auto subLine = rawLines[j].trim();
                if (subLine.isEmpty())
                    break;
                // 如果下一块缺失空行且直接遇到序号+时间轴，则提前结束本块
                if (subLine.containsOnly("0123456789")
                    && j + 1 < rawLines.size()
                    && rawLines[j + 1].contains("-->"))
                {
                    break;
                }
                textParts.add(subLine);
                ++j;
            }

            if (!textParts.isEmpty())
            {
                LyricLine entry;
                entry.timeSeconds = startSec;
                entry.endSeconds = std::max(startSec + 0.1, endSec);
                entry.text = textParts.joinIntoString(" ").trim();
                doc.lines.push_back(std::move(entry));
            }
            i = j;
        }

        if (!doc.lines.empty())
        {
            sortLines(doc.lines);
            doc.detectedFormat = juce::String::fromUTF8("SRT 字幕");
            return doc;
        }
    }

    for (const auto& rawLine : rawLines)
    {
        auto line = rawLine.trim();
        if (line.isEmpty())
            continue;

        // 跳过 YRC 头部 JSON 元数据行
        if (line.startsWithChar('{') && line.endsWithChar('}') && line.contains("\"c\""))
            continue;

        // 支持独立段落标题行: # 副歌
        if (line.startsWithChar('#'))
        {
            pendingSection = line.substring(1).trim();
            continue;
        }

        // 优先尝试 YRC 行格式: [12000,3200](12000,350,0)今...
        LyricLine yrcEntry;
        if (parseYrcLine(line, yrcEntry))
        {
            sawYrc = true;
            if (pendingSection.isNotEmpty() && yrcEntry.section.isEmpty())
            {
                yrcEntry.section = pendingSection;
                pendingSection.clear();
            }
            doc.lines.push_back(std::move(yrcEntry));
            continue;
        }

        std::vector<double> leadingTimestamps;
        bool isUntimedMarker = false;
        int pos = 0;

        while (pos < line.length() && line[pos] == '[')
        {
            const int closePos = line.indexOfChar(pos, ']');
            if (closePos < 0)
                break;

            const auto tagContent = line.substring(pos + 1, closePos).trim();
            double parsedTime = 0.0;

            if (tagContent == "--:--.---" || tagContent == "--:--.--")
            {
                isUntimedMarker = true;
            }
            else if (parseTimestamp(tagContent, parsedTime))
            {
                leadingTimestamps.push_back(parsedTime);
            }
            else
            {
                const int colon = tagContent.indexOfChar(':');
                if (colon > 0)
                {
                    const auto key = tagContent.substring(0, colon).trim().toLowerCase();
                    const auto val = tagContent.substring(colon + 1).trim();

                    if (key == "ti")
                        doc.metadata.title = val;
                    else if (key == "ar")
                        doc.metadata.artist = val;
                    else if (key == "al")
                        doc.metadata.album = val;
                    else if (key == "offset")
                        embeddedOffsetMs = val.getDoubleValue();
                    else if (key == "sec" || key == "section")
                        pendingSection = val;
                }
            }

            pos = closePos + 1;
            while (pos < line.length() && juce::CharacterFunctions::isWhitespace(line[pos]))
                ++pos;
        }

        if (isUntimedMarker && leadingTimestamps.empty())
        {
            juce::String section;
            SingerGroup group = SingerGroup::None;
            juce::String note;
            const auto body = extractStudioDirectives(line.substring(pos), section, group, note);

            LyricLine entry;
            entry.timeSeconds = -1.0;
            entry.hasTimestamp = false;
            entry.section = section.isNotEmpty() ? section : pendingSection;
            pendingSection.clear();
            entry.group = group;
            entry.vocalNote = note;
            entry.text = body.trim();
            if (entry.text.isNotEmpty())
                doc.lines.push_back(std::move(entry));
            continue;
        }

        if (!leadingTimestamps.empty())
        {
            juce::String section;
            SingerGroup group = SingerGroup::None;
            juce::String note;

            // 支持提取扩展句尾标记 {end:mm:ss.xxx}
            auto bodyStr = line.substring(pos).trimStart();
            double explicitEnd = -1.0;
            while (bodyStr.startsWithChar('{'))
            {
                const int cb = bodyStr.indexOfChar('}');
                if (cb < 0)
                    break;
                const auto inner = bodyStr.substring(1, cb).trim();
                const int colon = inner.indexOfChar(':');
                if (colon <= 0)
                    break;
                const auto key = inner.substring(0, colon).trim().toLowerCase();
                const auto val = inner.substring(colon + 1).trim();
                if (key == "sec" || key == "section")
                    section = val;
                else if (key == "grp" || key == "group" || key == "singer")
                    group = singerGroupFromTag(val);
                else if (key == "note" || key == "cue")
                    note = val;
                else if (key == "end")
                    parseTimestamp(val, explicitEnd);
                else
                    break;
                bodyStr = bodyStr.substring(cb + 1).trimStart();
            }

            const auto bodyAfterDirectives = bodyStr;

            if (section.isEmpty() && pendingSection.isNotEmpty())
            {
                section = pendingSection;
                pendingSection.clear();
            }

            for (size_t idx = 0; idx < leadingTimestamps.size(); ++idx)
            {
                const double t = leadingTimestamps[idx];
                LyricLine entry;
                entry.timeSeconds = t;
                entry.endSeconds = (idx == 0) ? explicitEnd : -1.0;
                entry.hasTimestamp = true;
                entry.section = (idx == 0) ? section : juce::String();
                entry.group = group;
                entry.vocalNote = note;

                juce::String plainText;
                std::vector<WordSpan> words;
                if (leadingTimestamps.size() == 1
                    && parseEnhancedWordTags(bodyAfterDirectives, t, plainText, words))
                {
                    sawEnhancedWord = true;
                    entry.text = std::move(plainText);
                    entry.words = std::move(words);
                }
                else
                {
                    entry.text = bodyAfterDirectives.trim();
                }

                doc.lines.push_back(std::move(entry));
            }
        }
    }

    if (std::abs(embeddedOffsetMs) > 0.001)
    {
        const double offsetSec = embeddedOffsetMs / 1000.0;
        for (auto& entry : doc.lines)
        {
            entry.timeSeconds = std::max(0.0, entry.timeSeconds - offsetSec);
            for (auto& w : entry.words)
            {
                w.startSeconds = std::max(0.0, w.startSeconds - offsetSec);
                w.endSeconds = std::max(w.startSeconds + 0.02, w.endSeconds - offsetSec);
            }
        }
    }

    sortLines(doc.lines);

    if (sawYrc)
        doc.detectedFormat = juce::String::fromUTF8("YRC 逐字");
    else if (sawEnhancedWord || doc.hasAnyWordTiming())
        doc.detectedFormat = juce::String::fromUTF8("增强逐字 LRC");
    else if (!doc.hasAnyTimedLine() && !doc.lines.empty())
        doc.detectedFormat = juce::String::fromUTF8("纯文本(待敲点)");
    else
        doc.detectedFormat = juce::String::fromUTF8("标准 LRC");

    return doc;
}

LrcDocument LrcParser::parseAndFormatPlainText(const juce::String& rawText,
                                               const PlainTextFormatOptions& options)
{
    // 如果粘贴文本本身已带 LRC / SRT / YRC 时间戳，直接走标准时间轴解析
    auto timedAttempt = parse(rawText, juce::String::fromUTF8("粘贴歌词.lrc"));
    if (timedAttempt.hasAnyTimedLine())
        return timedAttempt;

    LrcDocument doc;
    doc.sourceFileName = juce::String::fromUTF8("粘贴歌词.txt");
    doc.detectedFormat = juce::String::fromUTF8("纯文本(待敲点)");

    juce::StringArray rawLines;
    rawLines.addLines(rawText);

    juce::String pendingSection;
    SingerGroup currentGroup = SingerGroup::None;

    for (const auto& rawLine : rawLines)
    {
        // 清理多余制表符、全角空格与首尾空白
        auto cleaned = rawLine.replace("\t", " ")
                              .replace(juce::String::fromUTF8("　"), " ")
                              .trim();
        if (cleaned.isEmpty())
            continue;

        // 跳过纯分隔符行（如 --- / ===）
        if (cleaned.containsOnly("-=_*~·• "))
            continue;

        // 提取常见头部信息（歌名/歌手/作词/作曲）
        if (doc.lines.empty())
        {
            if (cleaned.startsWith(juce::String::fromUTF8("歌名：")) || cleaned.startsWith(juce::String::fromUTF8("歌名:")))
            {
                doc.metadata.title = cleaned.fromFirstOccurrenceOf(":", false, false)
                                         .fromFirstOccurrenceOf(juce::String::fromUTF8("："), false, false).trim();
                if (doc.metadata.title.isEmpty())
                    doc.metadata.title = cleaned.substring(3).trim();
                continue;
            }
            if (cleaned.startsWith(juce::String::fromUTF8("歌手：")) || cleaned.startsWith(juce::String::fromUTF8("演唱：")))
            {
                doc.metadata.artist = cleaned.substring(3).trim();
                continue;
            }
        }

        // 识别段落标题行（如 主歌 / [副歌] / Verse 1 / Chorus）
        juce::String detectedSec;
        if (tryParseSectionHeaderLine(cleaned, detectedSec))
        {
            pendingSection = detectedSec;
            continue;
        }

        // 去除行首序号（1. / 01、）
        cleaned = stripLeadingLineNumber(cleaned);

        // 合并连续多余空格
        while (cleaned.contains("  "))
            cleaned = cleaned.replace("  ", " ");

        // 识别行首歌手分工前缀（主唱：/ 合唱：/ 男：/ 女：）
        SingerGroup lineGroup = currentGroup;
        if (tryStripLeadingSingerPrefix(cleaned, lineGroup))
            currentGroup = lineGroup;

        if (cleaned.isEmpty())
            continue;

        // 提取行尾括号内的唱法批注
        juce::String note;
        if (options.extractParentheticalNotes)
            note = extractTrailingNote(cleaned);

        if (cleaned.isEmpty())
            continue;

        // 智能长句断行
        juce::StringArray pieces;
        if (options.autoSplitLongLines && cleaned.length() > std::max(8, options.maxCharsPerLine))
            pieces = splitLongLyricLine(cleaned, std::max(8, options.maxCharsPerLine));
        else
            pieces.add(cleaned);

        for (int i = 0; i < pieces.size(); ++i)
        {
            LyricLine entry;
            entry.timeSeconds = -1.0;
            entry.endSeconds = -1.0;
            entry.hasTimestamp = false;
            entry.text = pieces[i].trim();
            entry.group = lineGroup;
            if (i == 0 && pendingSection.isNotEmpty())
            {
                entry.section = pendingSection;
                pendingSection.clear();
            }
            if (i == 0 && note.isNotEmpty())
                entry.vocalNote = note;

            if (entry.text.isNotEmpty())
                doc.lines.push_back(std::move(entry));
        }
    }

    return doc;
}

juce::String LrcParser::serialize(const LrcDocument& doc)
{
    juce::String output;

    if (doc.metadata.title.isNotEmpty())
        output << "[ti:" << doc.metadata.title << "]\n";
    if (doc.metadata.artist.isNotEmpty())
        output << "[ar:" << doc.metadata.artist << "]\n";
    if (doc.metadata.album.isNotEmpty())
        output << "[al:" << doc.metadata.album << "]\n";

    auto sortedLines = doc.lines;
    sortLines(sortedLines);

    for (const auto& line : sortedLines)
    {
        if (line.hasTimestamp && line.timeSeconds >= 0.0)
            output << "[" << formatTimestamp(line.timeSeconds, true) << "]";
        else
            output << "[--:--.---]";

        if (line.section.isNotEmpty())
            output << "{sec:" << line.section << "}";
        if (line.group != SingerGroup::None)
            output << "{grp:" << singerGroupToTag(line.group) << "}";
        if (line.vocalNote.isNotEmpty())
            output << "{note:" << line.vocalNote << "}";
        if (line.hasTimestamp && line.endSeconds > line.timeSeconds)
            output << "{end:" << formatTimestamp(line.endSeconds, true) << "}";

        if (line.hasWordTiming())
        {
            for (const auto& w : line.words)
                output << "<" << formatTimestamp(w.startSeconds, true) << ">" << w.text;
            output << "<" << formatTimestamp(line.words.back().endSeconds, true) << ">";
        }
        else
        {
            output << line.text;
        }

        output << "\n";
    }

    return output;
}

juce::String LrcParser::serializeSrt(const LrcDocument& doc)
{
    auto sortedLines = doc.lines;
    sortLines(sortedLines);

    juce::String output;
    int index = 1;
    for (size_t i = 0; i < sortedLines.size(); ++i)
    {
        const auto& line = sortedLines[i];
        if (line.text.trim().isEmpty())
            continue;

        double endSec = line.endSeconds;
        if (endSec <= line.timeSeconds)
        {
            if (line.hasWordTiming())
                endSec = line.words.back().endSeconds;
            else if (i + 1 < sortedLines.size())
                endSec = std::min(sortedLines[i + 1].timeSeconds, line.timeSeconds + 5.0);
            else
                endSec = line.timeSeconds + estimateNaturalSingDuration(line.text);
        }
        endSec = std::max(line.timeSeconds + 0.2, endSec);

        output << index++ << "\n"
               << formatSrtTimestamp(line.timeSeconds) << " --> " << formatSrtTimestamp(endSec) << "\n"
               << line.text << "\n\n";
    }
    return output;
}

LyricPlaybackState LrcParser::evaluatePlayback(const std::vector<LyricLine>& lines,
                                               double effectiveTimeSeconds,
                                               double cueWindowSeconds)
{
    LyricPlaybackState state;
    if (lines.empty())
        return state;

    const double safeCueWindow = std::clamp(cueWindowSeconds, 1.0, 6.0);
    const int firstSingable = findNextNonEmptyLine(lines, 0);
    if (firstSingable < 0)
        return state;

    const double firstTime = lines[static_cast<size_t>(firstSingable)].timeSeconds;

    // 情况 1：第一句开唱前（仅当前奏 >= 2s 且进入临唱倒数窗口时，才弹出「前奏后进主歌」倒数）
    if (effectiveTimeSeconds < firstTime)
    {
        const double remaining = std::max(0.0, firstTime - effectiveTimeSeconds);
        state.currentIndex = -1;
        state.nextSingableIndex = firstSingable;
        state.lineProgress = 0.0;
        state.isBeforeFirstLine = true;
        state.countdownSeconds = remaining;
        state.interludeTotalSec = firstTime;
        state.isPreCount = (firstTime >= kMinIntroForPreCountSeconds && remaining <= safeCueWindow);
        return state;
    }

    // 仅在有效时间戳行中查找当前激活行（兼容部分已敲点、部分待敲点的混合状态）
    int activeIdx = -1;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
    {
        const auto& l = lines[static_cast<size_t>(i)];
        if (!l.hasTimestamp || l.timeSeconds < 0.0)
            continue;

        if (l.timeSeconds <= effectiveTimeSeconds)
            activeIdx = i;
        else
            break;
    }

    if (activeIdx < 0)
        return state;

    const auto& activeLine = lines[static_cast<size_t>(activeIdx)];
    const int nextSingable = findNextNonEmptyLine(lines, activeIdx + 1);
    state.nextSingableIndex = nextSingable;

    // 情况 2：显式空行休止符（仅当休止空档 >= 4s 且进入下一句临唱窗口时弹出间奏倒数）
    if (activeLine.text.trim().isEmpty())
    {
        int prevSingable = -1;
        for (int i = activeIdx - 1; i >= 0; --i)
        {
            const auto& prev = lines[static_cast<size_t>(i)];
            if (prev.hasTimestamp && prev.text.trim().isNotEmpty())
            {
                prevSingable = i;
                break;
            }
        }
        state.currentIndex = prevSingable;
        state.lineProgress = 1.0;

        if (nextSingable >= 0)
        {
            const double nextTime = lines[static_cast<size_t>(nextSingable)].timeSeconds;
            const double silentGap = std::max(0.0, nextTime - activeLine.timeSeconds);
            const double remaining = std::max(0.0, nextTime - effectiveTimeSeconds);
            state.countdownSeconds = remaining;
            state.interludeTotalSec = silentGap;
            state.isInterlude = (silentGap >= kMinSilentInterludeSeconds && remaining <= safeCueWindow);
        }
        else
        {
            state.isFinished = true;
        }
        return state;
    }

    state.currentIndex = activeIdx;
    const double lineStart = activeLine.timeSeconds;

    // 情况 3：存在后续有效歌词行
    if (nextSingable >= 0)
    {
        const double nextSingTime = lines[static_cast<size_t>(nextSingable)].timeSeconds;

        // 确定本句真实的唱完结束时间 sweepEnd：
        // 1) 逐字时间戳末字结束时间；2) 显式 endSeconds（SRT 或敲点按 E 标记）；3) 下一个空行休止符；4) 按字数自然推算
        double sweepEnd = nextSingTime;
        if (activeLine.hasWordTiming())
        {
            sweepEnd = std::clamp(activeLine.words.back().endSeconds, lineStart + 0.15, nextSingTime);
        }
        else if (activeLine.endSeconds > lineStart)
        {
            sweepEnd = std::clamp(activeLine.endSeconds, lineStart + 0.15, nextSingTime);
        }
        else if (activeIdx + 1 < nextSingable && lines[static_cast<size_t>(activeIdx + 1)].hasTimestamp)
        {
            sweepEnd = std::clamp(lines[static_cast<size_t>(activeIdx + 1)].timeSeconds, lineStart + 0.15, nextSingTime);
        }
        else if (nextSingTime - lineStart > kMinSilentInterludeSeconds + 1.5)
        {
            sweepEnd = std::min(nextSingTime, lineStart + estimateNaturalSingDuration(activeLine.text));
        }

        const double silentGap = std::max(0.0, nextSingTime - sweepEnd);
        const double remainingToNext = std::max(0.0, nextSingTime - effectiveTimeSeconds);

        state.currentLineEndSec = sweepEnd;
        state.lineProgress = std::clamp((effectiveTimeSeconds - lineStart) / std::max(0.05, sweepEnd - lineStart), 0.0, 1.0);

        // 仅当本句唱完后的真实静音空档 >= 4s，且已唱完本句并进入下一句开唱前的临唱窗口，才弹出间奏倒数！
        if (silentGap >= kMinSilentInterludeSeconds
            && effectiveTimeSeconds >= sweepEnd
            && remainingToNext <= safeCueWindow)
        {
            state.isInterlude = true;
            state.countdownSeconds = remainingToNext;
            state.interludeTotalSec = silentGap;
        }
        return state;
    }

    // 情况 4：最后一句歌词
    double lastEnd = lineStart + estimateNaturalSingDuration(activeLine.text);
    if (activeLine.hasWordTiming())
        lastEnd = std::max(lineStart + 0.5, activeLine.words.back().endSeconds);
    else if (activeLine.endSeconds > lineStart)
        lastEnd = std::max(lineStart + 0.5, activeLine.endSeconds);

    state.currentLineEndSec = lastEnd;
    const double elapsed = effectiveTimeSeconds - lineStart;
    state.lineProgress = std::clamp(elapsed / std::max(0.5, lastEnd - lineStart), 0.0, 1.0);
    if (effectiveTimeSeconds > lastEnd + 1.5)
        state.isFinished = true;

    return state;
}

WordProgressResult LrcParser::evaluateWordProgress(const LyricLine& line,
                                                   double effectiveTimeSeconds,
                                                   double fallbackLineEndSec)
{
    WordProgressResult result;
    if (!line.hasWordTiming())
        return result;

    result.usedWordTiming = true;
    const auto& words = line.words;
    const int count = static_cast<int>(words.size());

    int totalChars = 0;
    for (const auto& w : words)
        totalChars += std::max(1, w.text.length());

    if (effectiveTimeSeconds < words.front().startSeconds)
    {
        result.activeWordIndex = -1;
        result.activeWordFraction = 0.0;
        result.normalizedCharProgress = 0.0;
        return result;
    }

    int completedChars = 0;
    for (int i = 0; i < count; ++i)
    {
        const auto& w = words[static_cast<size_t>(i)];
        const double wEnd = (w.endSeconds > w.startSeconds)
            ? w.endSeconds
            : ((i + 1 < count) ? words[static_cast<size_t>(i + 1)].startSeconds : std::max(w.startSeconds + 0.25, fallbackLineEndSec));

        const int wChars = std::max(1, w.text.length());

        if (effectiveTimeSeconds < w.startSeconds)
        {
            result.activeWordIndex = i;
            result.activeWordFraction = 0.0;
            result.normalizedCharProgress = static_cast<double>(completedChars) / static_cast<double>(totalChars);
            return result;
        }

        if (effectiveTimeSeconds <= wEnd)
        {
            const double frac = std::clamp((effectiveTimeSeconds - w.startSeconds) / std::max(0.01, wEnd - w.startSeconds), 0.0, 1.0);
            result.activeWordIndex = i;
            result.activeWordFraction = frac;
            result.normalizedCharProgress = (static_cast<double>(completedChars) + frac * static_cast<double>(wChars))
                                            / static_cast<double>(totalChars);
            return result;
        }

        completedChars += wChars;
    }

    result.activeWordIndex = count;
    result.activeWordFraction = 1.0;
    result.normalizedCharProgress = 1.0;
    return result;
}

} // namespace studiolyric
