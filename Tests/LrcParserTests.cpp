#include "Model/LrcParser.h"
#include "Model/Localization.h"
#include "Network/QrCodeGenerator.h"

#include <cmath>
#include <iostream>

using studiolyric::LrcParser;
using studiolyric::QrCodeGenerator;
using studiolyric::SingerGroup;

namespace
{

int gFailures = 0;

void check(bool condition, const char* expr, int line)
{
    if (!condition)
    {
        std::cerr << "[FAIL] Line " << line << ": " << expr << std::endl;
        ++gFailures;
    }
}

void checkNear(double a, double b, double eps, const char* expr, int line)
{
    if (std::abs(a - b) > eps)
    {
        std::cerr << "[FAIL] Line " << line << ": " << expr
                  << " (actual=" << a << ", expected=" << b << ")" << std::endl;
        ++gFailures;
    }
}

#define EXPECT(cond) check((cond), #cond, __LINE__)
#define EXPECT_NEAR(a, b, eps) checkNear((a), (b), (eps), #a " ~= " #b, __LINE__)

void testTimestampParsingAndFormatting()
{
    double t = 0.0;
    EXPECT(LrcParser::parseTimestamp("01:23.45", t));
    EXPECT_NEAR(t, 83.45, 1e-6);

    EXPECT(LrcParser::parseTimestamp("[00:08.125]", t));
    EXPECT_NEAR(t, 8.125, 1e-6);

    EXPECT(LrcParser::parseTimestamp("<00:12.350>", t));
    EXPECT_NEAR(t, 12.35, 1e-6);

    EXPECT(LrcParser::parseTimestamp("02:05:50", t));
    EXPECT_NEAR(t, 125.50, 1e-6);

    EXPECT(!LrcParser::parseTimestamp("invalid", t));
    EXPECT(LrcParser::formatTimestamp(83.456, true) == "01:23.456");
    EXPECT(LrcParser::formatTimestamp(83.456, false) == "01:23.45");
}

void testLrcParseMultiTagDirectivesAndRoundTrip()
{
    const auto sample = juce::String::fromUTF8(
        "[ti:录音棚测试曲]\n"
        "[ar:测试歌手]\n"
        "[00:05.00]{sec:主歌 A}{grp:lead}{note:气声轻唱}第一句开场 ∨ 准备\n"
        "[00:08.50][00:30.250]{grp:chorus}这是副歌重复句\n"
        "[00:12.500]{sec:桥段}{grp:female}{note:渐强}第三句接唱\n");

    const auto doc = LrcParser::parse(sample, "demo.lrc");
    EXPECT(doc.metadata.title == juce::String::fromUTF8("录音棚测试曲"));
    EXPECT(doc.metadata.artist == juce::String::fromUTF8("测试歌手"));
    EXPECT(doc.lines.size() == 4);

    EXPECT(doc.lines[0].section == juce::String::fromUTF8("主歌 A"));
    EXPECT(doc.lines[0].group == SingerGroup::Lead);
    EXPECT(doc.lines[0].vocalNote == juce::String::fromUTF8("气声轻唱"));
    EXPECT(doc.lines[1].group == SingerGroup::Chorus);
    EXPECT(doc.lines[2].group == SingerGroup::Female);
    EXPECT(doc.lines[2].section == juce::String::fromUTF8("桥段"));

    // 序列化往返一致性（包含段落、歌手分组与唱法批注）
    const auto serialized = LrcParser::serialize(doc);
    const auto reparsed = LrcParser::parse(serialized, "demo.lrc");
    EXPECT(reparsed.lines.size() == doc.lines.size());
    for (size_t i = 0; i < doc.lines.size(); ++i)
    {
        EXPECT_NEAR(reparsed.lines[i].timeSeconds, doc.lines[i].timeSeconds, 0.002);
        EXPECT(reparsed.lines[i].text == doc.lines[i].text);
        EXPECT(reparsed.lines[i].section == doc.lines[i].section);
        EXPECT(reparsed.lines[i].group == doc.lines[i].group);
        EXPECT(reparsed.lines[i].vocalNote == doc.lines[i].vocalNote);
    }
}

void testEnhancedWordLrcAndYrc()
{
    // 1. 增强逐字 LRC (<mm:ss.xx>)
    const auto enhanced = juce::String::fromUTF8(
        "[00:10.00]{sec:副歌}{grp:lead}<00:10.00>今<00:10.50>天<00:11.00>我<00:12.00>\n");
    const auto doc1 = LrcParser::parse(enhanced, "word.lrc");
    EXPECT(doc1.lines.size() == 1);
    EXPECT(doc1.hasAnyWordTiming());
    EXPECT(doc1.lines[0].text == juce::String::fromUTF8("今天我"));
    EXPECT(doc1.lines[0].words.size() == 3);
    EXPECT(doc1.lines[0].section == juce::String::fromUTF8("副歌"));
    EXPECT(doc1.lines[0].group == SingerGroup::Lead);

    // 验证逐字进度：第 10.75s 应处于第 2 个字（index=1，"天" 10.50~11.00）的 50%
    const auto wp = LrcParser::evaluateWordProgress(doc1.lines[0], 10.75, 12.0);
    EXPECT(wp.usedWordTiming);
    EXPECT(wp.activeWordIndex == 1);
    EXPECT_NEAR(wp.activeWordFraction, 0.5, 1e-6);

    // 序列化往返保留逐字时间戳
    const auto roundTrip = LrcParser::parse(LrcParser::serialize(doc1), "word.lrc");
    EXPECT(roundTrip.lines.size() == 1);
    EXPECT(roundTrip.lines[0].words.size() == 3);
    EXPECT_NEAR(roundTrip.lines[0].words[1].startSeconds, 10.50, 0.002);
    EXPECT_NEAR(roundTrip.lines[0].words[2].endSeconds, 12.00, 0.002);

    // 2. 网易云 YRC 格式
    const auto yrc = juce::String::fromUTF8(
        "{\"t\":0,\"c\":[{\"tx\":\"作词\"}]}\n"
        "[12000,2000](12000,500,0)星(12500,500,0)空(13000,1000,0)下\n");
    const auto doc2 = LrcParser::parse(yrc, "song.yrc");
    EXPECT(doc2.lines.size() == 1);
    EXPECT(doc2.lines[0].hasWordTiming());
    EXPECT(doc2.lines[0].text == juce::String::fromUTF8("星空下"));
    EXPECT(doc2.lines[0].words.size() == 3);
    EXPECT_NEAR(doc2.lines[0].words[2].startSeconds, 13.0, 1e-6);
    EXPECT_NEAR(doc2.lines[0].words[2].endSeconds, 14.0, 1e-6);
}

void testPlaybackPreCountSweepAndInterlude()
{
    const auto sample = juce::String::fromUTF8(
        "[00:12.00]<00:12.00>慢<00:14.50>句<00:16.90>\n"
        "[00:17.20]{end:00:20.00}第二句歌词\n"
        "[00:32.00]真正间奏后的第三句\n");

    const auto doc = LrcParser::parse(sample);

    // 1. 长前奏前半段（2.0s，距第一句 10s）：不弹倒数框
    {
        const auto st = LrcParser::evaluatePlayback(doc.lines, 2.0, 4.0);
        EXPECT(st.currentIndex == -1);
        EXPECT(st.isBeforeFirstLine);
        EXPECT(!st.isPreCount);
        EXPECT(!st.isInterlude);
    }

    // 2. 前奏后临近进主歌（9.5s，距第一句 2.5s <= 4.0s）：弹出进唱倒数
    {
        const auto st = LrcParser::evaluatePlayback(doc.lines, 9.5, 4.0);
        EXPECT(st.currentIndex == -1);
        EXPECT(st.isBeforeFirstLine);
        EXPECT(st.isPreCount);
        EXPECT(!st.isInterlude);
        EXPECT_NEAR(st.countdownSeconds, 2.5, 1e-6);
    }

    // 3. 正常 5.2s 慢句（12.0s->16.9s，仅 0.3s 后接 17.2s）：绝不误弹间奏倒数
    {
        const auto st1 = LrcParser::evaluatePlayback(doc.lines, 14.0, 4.0);
        EXPECT(st1.currentIndex == 0);
        EXPECT(!st1.isInterlude);

        const auto st2 = LrcParser::evaluatePlayback(doc.lines, 17.0, 4.0);
        EXPECT(st2.currentIndex == 0);
        EXPECT(!st2.isInterlude);
    }

    // 4. 真正间奏（20.0s 唱完 -> 32.0s 下句，真实静音空档 12s）：
    //    间奏中段（24.0s，距下句 8s）不弹倒数；临近开唱（29.0s，距下句 3s）弹出间奏倒数
    {
        const auto midBreak = LrcParser::evaluatePlayback(doc.lines, 24.0, 4.0);
        EXPECT(midBreak.currentIndex == 1);
        EXPECT(!midBreak.isInterlude);

        const auto preResume = LrcParser::evaluatePlayback(doc.lines, 29.0, 4.0);
        EXPECT(preResume.currentIndex == 1);
        EXPECT(preResume.isInterlude);
        EXPECT_NEAR(preResume.lineProgress, 1.0, 1e-6);
        EXPECT_NEAR(preResume.countdownSeconds, 3.0, 1e-6);
    }

    const unsigned char bomBytes[] = { 0xEF, 0xBB, 0xBF, '[', '0', '0', ':', '0', '1', '.', '0', '0', ']', 'O', 'K' };
    EXPECT(LrcParser::decodeBytesWithFallback(bomBytes, sizeof(bomBytes)) == "[00:01.00]OK");
}

void testPlainTextAutoFormatAndUntimedRoundTrip()
{
    const auto pasted = juce::String::fromUTF8(
        "歌名：原创小样\n"
        "歌手：测试歌手\n\n"
        "主歌\n"
        "1. 主唱：今天风有点凉（气声）\n"
        "   推开录音棚的门，准备把最真实的旋律留在这里，让每一句都清晰动人\n\n"
        "[副歌]\n"
        "合唱：一起唱出这一段副歌\n");

    studiolyric::PlainTextFormatOptions opts;
    opts.autoSplitLongLines = true;
    opts.maxCharsPerLine = 18;
    opts.extractParentheticalNotes = true;

    const auto doc = LrcParser::parseAndFormatPlainText(pasted, opts);
    EXPECT(doc.metadata.title == juce::String::fromUTF8("原创小样"));
    EXPECT(doc.metadata.artist == juce::String::fromUTF8("测试歌手"));
    EXPECT(!doc.hasAnyTimedLine());
    EXPECT(doc.lines.size() >= 4);

    // 验证段落、角色与括号批注自动提取
    EXPECT(doc.lines[0].section == juce::String::fromUTF8("主歌"));
    EXPECT(doc.lines[0].group == SingerGroup::Lead);
    EXPECT(doc.lines[0].vocalNote == juce::String::fromUTF8("气声"));
    EXPECT(doc.lines[0].text == juce::String::fromUTF8("今天风有点凉"));

    // 最后一句应为副歌 + 合唱
    EXPECT(doc.lines.back().section == juce::String::fromUTF8("副歌"));
    EXPECT(doc.lines.back().group == SingerGroup::Chorus);
    EXPECT(doc.lines.back().text == juce::String::fromUTF8("一起唱出这一段副歌"));

    // 验证无时间戳文档序列化入工程后往返不丢失
    const auto serialized = LrcParser::serialize(doc);
    const auto reparsed = LrcParser::parse(serialized);
    EXPECT(reparsed.lines.size() == doc.lines.size());
    EXPECT(!reparsed.hasAnyTimedLine());
    EXPECT(reparsed.lines[0].section == juce::String::fromUTF8("主歌"));
    EXPECT(reparsed.lines[0].group == SingerGroup::Lead);
    EXPECT(reparsed.lines.back().text == juce::String::fromUTF8("一起唱出这一段副歌"));
}

void testSrtImportExportAndEndTimeSweep()
{
    const auto srtText = juce::String::fromUTF8(
        "1\n"
        "00:00:06,000 --> 00:00:09,000\n"
        "第一句 SRT 字幕\n\n"
        "2\n"
        "00:00:11,500 --> 00:00:14,500\n"
        "第二句 SRT 字幕\n");

    const auto doc = LrcParser::parse(srtText, "track.srt");
    EXPECT(doc.lines.size() == 2);
    EXPECT(doc.detectedFormat == juce::String::fromUTF8("SRT 字幕"));
    EXPECT_NEAR(doc.lines[0].timeSeconds, 6.0, 1e-6);
    EXPECT_NEAR(doc.lines[0].endSeconds, 9.0, 1e-6);
    EXPECT(doc.lines[0].text == juce::String::fromUTF8("第一句 SRT 字幕"));

    // 在 7.5s 处于第一句 6.0~9.0 的正中 50%，在 9.5s 应已完成第一句扫色 (100%)
    const auto mid = LrcParser::evaluatePlayback(doc.lines, 7.5);
    EXPECT(mid.currentIndex == 0);
    EXPECT_NEAR(mid.lineProgress, 0.5, 1e-6);

    const auto afterEnd = LrcParser::evaluatePlayback(doc.lines, 9.5);
    EXPECT(afterEnd.currentIndex == 0);
    EXPECT_NEAR(afterEnd.lineProgress, 1.0, 1e-6);

    // SRT 序列化往返一致性
    const auto exportedSrt = LrcParser::serializeSrt(doc);
    const auto reparsed = LrcParser::parse(exportedSrt, "track.srt");
    EXPECT(reparsed.lines.size() == 2);
    EXPECT_NEAR(reparsed.lines[1].timeSeconds, 11.5, 0.002);
    EXPECT_NEAR(reparsed.lines[1].endSeconds, 14.5, 0.002);
    EXPECT(reparsed.lines[1].text == juce::String::fromUTF8("第二句 SRT 字幕"));
}

void testQrCodeGeneratorIsoStructure()
{
    // 1. 短局域网 URL (<= 26 字节) -> V2-M (25x25)
    const auto qr2 = QrCodeGenerator::encodeText("http://192.168.1.28:8765");
    EXPECT(qr2.isValid());
    EXPECT(qr2.size == 25);

    // 验证三个 7x7 定位符中心与边界、固定暗模块 (size-8, 8) 以及时序线
    EXPECT(qr2.get(0, 0) && qr2.get(3, 3) && qr2.get(6, 6));
    EXPECT(!qr2.get(1, 1) && !qr2.get(0, 7) && !qr2.get(7, 0));
    EXPECT(qr2.get(0, qr2.size - 1) && qr2.get(3, qr2.size - 4));
    EXPECT(qr2.get(qr2.size - 1, 0) && qr2.get(qr2.size - 4, 3));
    EXPECT(qr2.get(qr2.size - 8, 8));
    EXPECT(qr2.get(6, 8) && !qr2.get(6, 9) && qr2.get(6, 10));

    // 2. 中等 URL (27~42 字节) -> V3-M (29x29)
    const auto qr3 = QrCodeGenerator::encodeText("http://192.168.100.205:8765/booth");
    EXPECT(qr3.isValid());
    EXPECT(qr3.size == 29);
    EXPECT(qr3.get(qr3.size - 8, 8));

    // 3. 更长 URL -> V5-L (37x37)
    const auto qr5 = QrCodeGenerator::encodeText("http://192.168.100.205:8765/studiolyric/session/vocal-booth-1");
    EXPECT(qr5.isValid());
    EXPECT(qr5.size == 37);
}

void testLocalizationResolution()
{
    EXPECT(!studiolyric::resolveIsEnglish(studiolyric::AppLanguage::Chinese));
    EXPECT(studiolyric::resolveIsEnglish(studiolyric::AppLanguage::English));
    EXPECT(studiolyric::tr(false, "演唱", "Sing") == juce::String::fromUTF8("演唱"));
    EXPECT(studiolyric::tr(true, "演唱", "Sing") == juce::String("Sing"));
    EXPECT(studiolyric::singerGroupLabel(SingerGroup::Lead, false) == juce::String::fromUTF8("主唱"));
    EXPECT(studiolyric::singerGroupLabel(SingerGroup::Lead, true) == juce::String("Lead"));
    EXPECT(studiolyric::singerGroupLabel(SingerGroup::Chorus, true) == juce::String("Chorus"));
}

} // namespace

int main()
{
    testTimestampParsingAndFormatting();
    testLrcParseMultiTagDirectivesAndRoundTrip();
    testEnhancedWordLrcAndYrc();
    testPlaybackPreCountSweepAndInterlude();
    testPlainTextAutoFormatAndUntimedRoundTrip();
    testSrtImportExportAndEndTimeSweep();
    testQrCodeGeneratorIsoStructure();
    testLocalizationResolution();

    if (gFailures == 0)
    {
        std::cout << "[PASS] All StudioLyric V2.3 LrcParser, QR & i18n tests passed." << std::endl;
        return 0;
    }

    std::cerr << "[FAIL] Total failures: " << gFailures << std::endl;
    return 1;
}
