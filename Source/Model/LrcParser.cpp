#include "LrcParser.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

#if JUCE_MAC
#include <CoreFoundation/CoreFoundation.h>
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
        if (lines[static_cast<size_t>(i)].text.trim().isNotEmpty())
            return i;
    }
    return -1;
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
        int pos = 0;

        while (pos < line.length() && line[pos] == '[')
        {
            const int closePos = line.indexOfChar(pos, ']');
            if (closePos < 0)
                break;

            const auto tagContent = line.substring(pos + 1, closePos).trim();
            double parsedTime = 0.0;

            if (parseTimestamp(tagContent, parsedTime))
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

        if (!leadingTimestamps.empty())
        {
            juce::String section;
            SingerGroup group = SingerGroup::None;
            juce::String note;

            const auto bodyAfterDirectives = extractStudioDirectives(line.substring(pos), section, group, note);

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
    else
        doc.detectedFormat = juce::String::fromUTF8("标准 LRC");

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
        output << "[" << formatTimestamp(line.timeSeconds, true) << "]";

        if (line.section.isNotEmpty())
            output << "{sec:" << line.section << "}";
        if (line.group != SingerGroup::None)
            output << "{grp:" << singerGroupToTag(line.group) << "}";
        if (line.vocalNote.isNotEmpty())
            output << "{note:" << line.vocalNote << "}";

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

LyricPlaybackState LrcParser::evaluatePlayback(const std::vector<LyricLine>& lines, double effectiveTimeSeconds)
{
    LyricPlaybackState state;
    if (lines.empty())
        return state;

    const int firstSingable = findNextNonEmptyLine(lines, 0);
    if (firstSingable < 0)
        return state;

    const double firstTime = lines[static_cast<size_t>(firstSingable)].timeSeconds;

    if (effectiveTimeSeconds < firstTime)
    {
        state.currentIndex = -1;
        state.nextSingableIndex = firstSingable;
        state.lineProgress = 0.0;
        state.isPreCount = true;
        state.countdownSeconds = std::max(0.0, firstTime - effectiveTimeSeconds);
        state.interludeTotalSec = std::max(firstTime, kInterludeThresholdSeconds);
        return state;
    }

    int activeIdx = 0;
    auto it = std::upper_bound(
        lines.begin(),
        lines.end(),
        effectiveTimeSeconds,
        [](double t, const LyricLine& line) { return t < line.timeSeconds; });

    if (it != lines.begin())
        activeIdx = static_cast<int>(std::distance(lines.begin(), it)) - 1;

    const auto& activeLine = lines[static_cast<size_t>(activeIdx)];
    const int nextSingable = findNextNonEmptyLine(lines, activeIdx + 1);
    state.nextSingableIndex = nextSingable;

    if (activeLine.text.trim().isEmpty())
    {
        int prevSingable = -1;
        for (int i = activeIdx - 1; i >= 0; --i)
        {
            if (lines[static_cast<size_t>(i)].text.trim().isNotEmpty())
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
            state.isInterlude = true;
            state.countdownSeconds = std::max(0.0, nextTime - effectiveTimeSeconds);
            state.interludeTotalSec = std::max(0.1, nextTime - activeLine.timeSeconds);
        }
        else
        {
            state.isFinished = true;
        }
        return state;
    }

    state.currentIndex = activeIdx;
    const double lineStart = activeLine.timeSeconds;

    if (activeIdx + 1 < static_cast<int>(lines.size()))
    {
        const double nextRawTime = lines[static_cast<size_t>(activeIdx + 1)].timeSeconds;

        if (nextSingable >= 0)
        {
            const double nextSingTime = lines[static_cast<size_t>(nextSingable)].timeSeconds;
            const double singGap = std::max(0.001, nextSingTime - lineStart);

            if (singGap > kInterludeThresholdSeconds && activeIdx + 1 == nextSingable)
            {
                double sweepEnd = lineStart + std::max(0.5, std::min(singGap - 0.5, estimateNaturalSingDuration(activeLine.text)));
                if (activeLine.hasWordTiming())
                    sweepEnd = std::clamp(activeLine.words.back().endSeconds, lineStart + 0.2, nextSingTime - 0.2);
                else if (activeLine.endSeconds > lineStart)
                    sweepEnd = std::clamp(activeLine.endSeconds, lineStart + 0.2, nextSingTime - 0.2);

                state.currentLineEndSec = sweepEnd;
                const double remainingToNext = std::max(0.0, nextSingTime - effectiveTimeSeconds);

                state.lineProgress = std::clamp((effectiveTimeSeconds - lineStart) / std::max(0.1, sweepEnd - lineStart), 0.0, 1.0);

                if (effectiveTimeSeconds >= sweepEnd || remainingToNext <= kInterludeThresholdSeconds)
                {
                    state.isInterlude = true;
                    state.countdownSeconds = remainingToNext;
                    state.interludeTotalSec = std::max(0.1, nextSingTime - sweepEnd);
                }
                return state;
            }
        }

        const double effectiveEnd = (activeLine.endSeconds > lineStart && activeLine.endSeconds < nextRawTime)
            ? activeLine.endSeconds
            : nextRawTime;
        state.currentLineEndSec = effectiveEnd;
        state.lineProgress = std::clamp((effectiveTimeSeconds - lineStart) / std::max(0.05, effectiveEnd - lineStart), 0.0, 1.0);
        return state;
    }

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
