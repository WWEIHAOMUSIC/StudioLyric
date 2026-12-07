#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>
#include "Model/LrcParser.h"
#include "Model/AppearanceSettings.h"

namespace studiolyric
{

class SidebarPanel final : public juce::Component,
                           private juce::ListBoxModel
{
public:
    SidebarPanel(std::function<void(const AppearanceSettings&)> onAppearanceChange,
                 std::function<void(double)> onJumpToTime,
                 std::function<void(juce::Rectangle<int>)> onAboutClick);
    ~SidebarPanel() override = default;

    void setDocument(const LrcDocument& doc);
    void setAppearance(const AppearanceSettings& newSettings);
    void setActiveTime(double effectiveTimeSec);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct SectionEntry
    {
        juce::String title;
        double timeSeconds = 0.0;
        int lineIndex = 0;
    };

    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;

    void rebuildSectionsAndStats();
    void updateToggleVisuals();
    void applyLocalizedText();

    std::function<void(const AppearanceSettings&)> onSettingsChanged;
    std::function<void(double)> onJumpRequested;
    std::function<void(juce::Rectangle<int>)> onAboutRequested;

    LrcDocument document;
    AppearanceSettings settings;
    std::vector<SectionEntry> sections;
    int activeSectionIdx = -1;

    int groupCounts[5] { 0, 0, 0, 0, 0 };

    juce::ListBox sectionList;

    // 底部 XM Lyrics Mate 风格胶囊分段开关（布局 + 整行/扫色/逐字三档）
    juce::TextButton scrollModeBtn;
    juce::TextButton ktvModeBtn;
    juce::TextButton wholeLineBtn;
    juce::TextButton lineHighlightBtn;
    juce::TextButton wordHighlightBtn;
    juce::TextButton aboutSupportBtn;
    juce::TextButton langToggleBtn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SidebarPanel)
};

} // namespace studiolyric
