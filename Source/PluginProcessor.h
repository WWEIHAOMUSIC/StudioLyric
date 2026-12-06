#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Model/LrcParser.h"
#include "Model/AppearanceSettings.h"
#include "Network/RemoteSyncServer.h"

class StudioLyricAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* kOffsetParamId = "offsetMs";

    StudioLyricAudioProcessor();
    ~StudioLyricAudioProcessor() override = default;

    //==============================================================================
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    //==============================================================================
    // 宿主实时时间轴与节拍快照（无锁读取，供主窗、副屏与未来 V2.1 局域网投屏共用）
    struct TransportSnapshot
    {
        double timeSeconds = 0.0;
        double bpm = 120.0;
        double ppqPosition = 0.0;
        double ppqBarStart = 0.0;
        int barNumber = 1;
        int timeSigNumerator = 4;
        int timeSigDenominator = 4;
        bool hasBeatInfo = false;
        bool isPlaying = false;
        bool isRecording = false;
        bool hasHostPosition = false;
        uint64_t updateCounter = 0;
    };

    TransportSnapshot getTransportSnapshot() const noexcept;
    float getOffsetMs() const noexcept;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    //==============================================================================
    // 歌词与外观状态访问（仅限 MessageThread / 状态序列化线程调用，绝不在 processBlock 中调用）
    studiolyric::LrcDocument getLrcDocumentCopy() const;
    void setLrcDocument(studiolyric::LrcDocument newDoc);
    bool loadLrcFromFile(const juce::File& file, juce::String& errorOut);
    bool saveLrcToFile(const juce::File& file, juce::String& errorOut) const;

    studiolyric::AppearanceSettings getAppearanceSettings() const;
    void setAppearanceSettings(const studiolyric::AppearanceSettings& newSettings);

    uint64_t getDataRevision() const noexcept { return dataRevision.load(std::memory_order_acquire); }

    studiolyric::RemoteSyncServer& getRemoteSyncServer() noexcept { return remoteSyncServer; }

    int getSavedEditorWidth() const noexcept { return savedEditorWidth.load(std::memory_order_relaxed); }
    int getSavedEditorHeight() const noexcept { return savedEditorHeight.load(std::memory_order_relaxed); }
    void setSavedEditorSize(int width, int height) noexcept
    {
        savedEditorWidth.store(width, std::memory_order_relaxed);
        savedEditorHeight.store(height, std::memory_order_relaxed);
    }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* offsetMsRawParam = nullptr;

    // 无锁宿主同步原子状态
    std::atomic<double> hostTimeSeconds { 0.0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<double> hostPpqPosition { 0.0 };
    std::atomic<double> hostPpqBarStart { 0.0 };
    std::atomic<int> hostBarNumber { 1 };
    std::atomic<int> hostTimeSigNum { 4 };
    std::atomic<int> hostTimeSigDen { 4 };
    std::atomic<bool> hostHasBeatInfo { false };
    std::atomic<bool> hostIsPlaying { false };
    std::atomic<bool> hostIsRecording { false };
    std::atomic<bool> hostHasPosition { false };
    std::atomic<uint64_t> hostUpdateCounter { 0 };

    mutable juce::CriticalSection stateLock;
    studiolyric::LrcDocument lrcDocument;
    studiolyric::AppearanceSettings appearanceSettings;
    std::atomic<uint64_t> dataRevision { 1 };
    studiolyric::RemoteSyncServer remoteSyncServer;

    std::atomic<int> savedEditorWidth { 1080 };
    std::atomic<int> savedEditorHeight { 660 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StudioLyricAudioProcessor)
};
