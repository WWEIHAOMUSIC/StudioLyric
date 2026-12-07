#include "PluginProcessor.h"
#include "PluginEditor.h"

StudioLyricAudioProcessor::StudioLyricAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    offsetMsRawParam = apvts.getRawParameterValue(kOffsetParamId);
    setLatencySamples(0);

    remoteSyncServer.setHostContextProvider([this](studiolyric::KaraokeRenderContext& outCtx) {
        const auto snap = getTransportSnapshot();
        if (!snap.hasHostPosition)
            return false;

        const float offMs = getOffsetMs();
        outCtx.effectiveTimeSec = std::max(0.0, snap.timeSeconds + static_cast<double>(offMs) / 1000.0);
        outCtx.isPlaying = snap.isPlaying;
        outCtx.isRecording = snap.isRecording;
        outCtx.hasHostSync = true;
        outCtx.hasBeatInfo = snap.hasBeatInfo;
        outCtx.bpm = snap.bpm;
        outCtx.ppqPosition = snap.ppqPosition;
        outCtx.ppqBarStart = snap.ppqBarStart;
        outCtx.barNumber = snap.barNumber;
        outCtx.timeSigNum = snap.timeSigNumerator;
        outCtx.timeSigDen = snap.timeSigDenominator;
        outCtx.offsetMs = offMs;
        outCtx.isEnglish = getAppearanceSettings().isEnglish();
        return true;
    });
}

juce::AudioProcessorValueTreeState::ParameterLayout StudioLyricAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kOffsetParamId, 1 },
        "Lyric Offset (ms)",
        juce::NormalisableRange<float>(-2000.0f, 2000.0f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    return { params.begin(), params.end() };
}

void StudioLyricAudioProcessor::prepareToPlay(double, int)
{
    setLatencySamples(0);
}

void StudioLyricAudioProcessor::releaseResources()
{
}

bool StudioLyricAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
    {
        return false;
    }

    return mainIn == mainOut;
}

void StudioLyricAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    // 1. 仅清零多余的输出通道；输入音频数据原样无损直通，零延迟
    const auto totalNumInputChannels = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();
    for (auto ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    // 2. 无锁采集宿主 PlayHead 绝对时间、播放态、录音态、BPM、小节与拍号
    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            hostHasPosition.store(true, std::memory_order_relaxed);
            hostIsPlaying.store(pos->getIsPlaying(), std::memory_order_relaxed);
            hostIsRecording.store(pos->getIsRecording(), std::memory_order_relaxed);

            if (const auto timeSec = pos->getTimeInSeconds())
                hostTimeSeconds.store(std::max(0.0, *timeSec), std::memory_order_relaxed);

            if (const auto bpm = pos->getBpm())
            {
                if (*bpm > 1.0)
                    hostBpm.store(*bpm, std::memory_order_relaxed);
            }

            if (const auto ppq = pos->getPpqPosition())
            {
                hostPpqPosition.store(*ppq, std::memory_order_relaxed);
                hostHasBeatInfo.store(true, std::memory_order_relaxed);
            }

            if (const auto barStart = pos->getPpqPositionOfLastBarStart())
                hostPpqBarStart.store(*barStart, std::memory_order_relaxed);

            if (const auto barCount = pos->getBarCount())
                hostBarNumber.store(static_cast<int>(*barCount) + 1, std::memory_order_relaxed);

            if (const auto timeSig = pos->getTimeSignature())
            {
                if (timeSig->numerator > 0 && timeSig->denominator > 0)
                {
                    hostTimeSigNum.store(timeSig->numerator, std::memory_order_relaxed);
                    hostTimeSigDen.store(timeSig->denominator, std::memory_order_relaxed);
                }
            }

            hostUpdateCounter.fetch_add(1, std::memory_order_release);
        }
    }
}

StudioLyricAudioProcessor::TransportSnapshot StudioLyricAudioProcessor::getTransportSnapshot() const noexcept
{
    TransportSnapshot snap;
    snap.updateCounter = hostUpdateCounter.load(std::memory_order_acquire);
    snap.timeSeconds = hostTimeSeconds.load(std::memory_order_relaxed);
    snap.bpm = hostBpm.load(std::memory_order_relaxed);
    snap.ppqPosition = hostPpqPosition.load(std::memory_order_relaxed);
    snap.ppqBarStart = hostPpqBarStart.load(std::memory_order_relaxed);
    snap.barNumber = hostBarNumber.load(std::memory_order_relaxed);
    snap.timeSigNumerator = hostTimeSigNum.load(std::memory_order_relaxed);
    snap.timeSigDenominator = hostTimeSigDen.load(std::memory_order_relaxed);
    snap.hasBeatInfo = hostHasBeatInfo.load(std::memory_order_relaxed);
    snap.isPlaying = hostIsPlaying.load(std::memory_order_relaxed);
    snap.isRecording = hostIsRecording.load(std::memory_order_relaxed);
    snap.hasHostPosition = hostHasPosition.load(std::memory_order_relaxed);
    return snap;
}

float StudioLyricAudioProcessor::getOffsetMs() const noexcept
{
    return offsetMsRawParam != nullptr ? offsetMsRawParam->load(std::memory_order_relaxed) : 0.0f;
}

studiolyric::LrcDocument StudioLyricAudioProcessor::getLrcDocumentCopy() const
{
    const juce::ScopedLock lock(stateLock);
    return lrcDocument;
}

void StudioLyricAudioProcessor::setLrcDocument(studiolyric::LrcDocument newDoc)
{
    studiolyric::LrcParser::sortLines(newDoc.lines);
    if (newDoc.detectedFormat.isEmpty())
        newDoc.detectedFormat = newDoc.hasAnyWordTiming()
            ? juce::String::fromUTF8("增强逐字 LRC")
            : juce::String::fromUTF8("标准 LRC");

    {
        const juce::ScopedLock lock(stateLock);
        lrcDocument = std::move(newDoc);
        remoteSyncServer.updateDocumentAndAppearance(lrcDocument, appearanceSettings);
    }
    dataRevision.fetch_add(1, std::memory_order_release);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

bool StudioLyricAudioProcessor::loadLrcFromFile(const juce::File& file, juce::String& errorOut)
{
    if (!file.existsAsFile())
    {
        errorOut = juce::String::fromUTF8("文件不存在。");
        return false;
    }

    juce::MemoryBlock rawBytes;
    if (!file.loadFileAsData(rawBytes))
    {
        errorOut = juce::String::fromUTF8("无法读取文件内容。");
        return false;
    }

    const auto decodedText = studiolyric::LrcParser::decodeBytesWithFallback(rawBytes.getData(), rawBytes.getSize());
    auto parsed = studiolyric::LrcParser::parse(decodedText, file.getFileName());

    if (parsed.lines.empty())
    {
        errorOut = juce::String::fromUTF8("未解析到带时间戳的歌词行（支持标准 LRC、逐字增强 LRC、YRC 及 SRT 字幕）。");
        return false;
    }

    setLrcDocument(std::move(parsed));
    return true;
}

bool StudioLyricAudioProcessor::saveLrcToFile(const juce::File& file, juce::String& errorOut) const
{
    const auto docCopy = getLrcDocumentCopy();
    const auto textOut = file.hasFileExtension(".srt")
        ? studiolyric::LrcParser::serializeSrt(docCopy)
        : studiolyric::LrcParser::serialize(docCopy);

    if (!file.replaceWithText(textOut, false, false, "\n"))
    {
        errorOut = juce::String::fromUTF8("写入文件失败，请检查目标目录权限。");
        return false;
    }

    return true;
}

studiolyric::AppearanceSettings StudioLyricAudioProcessor::getAppearanceSettings() const
{
    const juce::ScopedLock lock(stateLock);
    return appearanceSettings;
}

void StudioLyricAudioProcessor::setAppearanceSettings(const studiolyric::AppearanceSettings& newSettings)
{
    auto clamped = newSettings;
    clamped.clamp();
    {
        const juce::ScopedLock lock(stateLock);
        appearanceSettings = clamped;
        remoteSyncServer.updateDocumentAndAppearance(lrcDocument, appearanceSettings);
    }
    dataRevision.fetch_add(1, std::memory_order_release);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void StudioLyricAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto root = std::make_unique<juce::XmlElement>("StudioLyricState");
    root->setAttribute("version", 2);
    root->setAttribute("editorWidth", savedEditorWidth.load(std::memory_order_relaxed));
    root->setAttribute("editorHeight", savedEditorHeight.load(std::memory_order_relaxed));

    if (auto apvtsXml = apvts.copyState().createXml())
        root->addChildElement(apvtsXml.release());

    {
        const juce::ScopedLock lock(stateLock);

        root->addChildElement(appearanceSettings.toXml().release());

        auto lyricsXml = std::make_unique<juce::XmlElement>("Lyrics");
        lyricsXml->setAttribute("fileName", lrcDocument.sourceFileName);
        lyricsXml->setAttribute("title", lrcDocument.metadata.title);
        lyricsXml->setAttribute("artist", lrcDocument.metadata.artist);
        lyricsXml->setAttribute("album", lrcDocument.metadata.album);
        lyricsXml->addTextElement(studiolyric::LrcParser::serialize(lrcDocument));
        root->addChildElement(lyricsXml.release());
    }

    copyXmlToBinary(*root, destData);
}

void StudioLyricAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const auto root = getXmlFromBinary(data, sizeInBytes);
    if (root == nullptr || !root->hasTagName("StudioLyricState"))
        return;

    savedEditorWidth.store(std::clamp(root->getIntAttribute("editorWidth", 1080), 680, 3840), std::memory_order_relaxed);
    savedEditorHeight.store(std::clamp(root->getIntAttribute("editorHeight", 660), 420, 2160), std::memory_order_relaxed);

    if (auto* apvtsXml = root->getChildByName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*apvtsXml));

    {
        const juce::ScopedLock lock(stateLock);

        if (auto* appXml = root->getChildByName("Appearance"))
            appearanceSettings = studiolyric::AppearanceSettings::fromXml(appXml);

        if (auto* lyricsXml = root->getChildByName("Lyrics"))
        {
            const auto fileName = lyricsXml->getStringAttribute("fileName");
            const auto serialized = lyricsXml->getAllSubText();
            auto parsed = studiolyric::LrcParser::parse(serialized, fileName);

            if (parsed.metadata.title.isEmpty())
                parsed.metadata.title = lyricsXml->getStringAttribute("title");
            if (parsed.metadata.artist.isEmpty())
                parsed.metadata.artist = lyricsXml->getStringAttribute("artist");
            if (parsed.metadata.album.isEmpty())
                parsed.metadata.album = lyricsXml->getStringAttribute("album");

            lrcDocument = std::move(parsed);
        }

        remoteSyncServer.updateDocumentAndAppearance(lrcDocument, appearanceSettings);
    }

    dataRevision.fetch_add(1, std::memory_order_release);
}

juce::AudioProcessorEditor* StudioLyricAudioProcessor::createEditor()
{
    return new StudioLyricAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StudioLyricAudioProcessor();
}
