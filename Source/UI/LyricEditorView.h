#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Model/LrcParser.h"

namespace studiolyric
{

class LyricEditorView final : public juce::Component,
                              private juce::TableListBoxModel
{
public:
    LyricEditorView(std::function<void(LrcDocument)> onDocEdited,
                    std::function<void()> onRequestExport,
                    std::function<double()> getCurrentTimeCallback);
    ~LyricEditorView() override = default;

    void setDocument(const LrcDocument& doc);
    void setEnglish(bool en);
    void setActivePlayRow(int rawRowIndex);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    enum ColumnIds
    {
        kIndexCol = 1,
        kTimeCol = 2,
        kSectionCol = 3,
        kGroupCol = 4,
        kTextCol = 5,
        kNoteCol = 6,
        kActionsCol = 7
    };

    enum class EditableField
    {
        Timestamp,
        Section,
        LyricText,
        VocalNote
    };

    class EditableTextCell;
    class GroupComboCell;
    class RowActionCell;

    int getNumRows() override;
    void paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
    void paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
    juce::Component* refreshComponentForCell(int rowNumber, int columnId, bool isRowSelected, juce::Component* existingComponentToUpdate) override;

    void updateRowField(int rowNumber, EditableField field, const juce::String& newValue);
    void updateRowGroup(int rowNumber, SingerGroup group);
    void nudgeRowTime(int rowNumber, double deltaSeconds);
    void stampRowToCurrentTime(int rowNumber);
    void deleteRow(int rowNumber);
    void addNewRow(bool atCurrentPlayTime);
    void sortDocumentByTime();
    void applyLocalizedText();
    void commitChanges();

    LrcDocument document;
    int activePlayRow = -1;
    bool isEnglish = false;

    std::function<void(LrcDocument)> onDocumentEdited;
    std::function<void()> onExportRequested;
    std::function<double()> getCurrentPlayTime;

    juce::TextButton addRowBtn;
    juce::TextButton insertAtNowBtn;
    juce::TextButton sortBtn;
    juce::TextButton exportBtn;
    juce::Label hintLabel;

    juce::TableListBox table;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LyricEditorView)
};

} // namespace studiolyric
