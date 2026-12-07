#include "LyricEditorView.h"
#include "Model/Localization.h"
#include "LookAndFeel.h"

#include <algorithm>

namespace studiolyric
{

class LyricEditorView::EditableTextCell final : public juce::Label
{
public:
    EditableTextCell(LyricEditorView& ownerRef, EditableField targetField)
        : owner(ownerRef), field(targetField)
    {
        setEditable(false, true, true);
        setJustificationType((field == EditableField::Timestamp || field == EditableField::Section)
                                 ? juce::Justification::centred
                                 : juce::Justification::centredLeft);
        setFont(makeStudioFont(field == EditableField::LyricText ? 14.0f : 12.5f, false));

        juce::Colour textCol(0xFFE2E8F0);
        if (field == EditableField::Timestamp)
            textCol = juce::Colour(0xFFFFD166);
        else if (field == EditableField::Section)
            textCol = juce::Colour(0xFF93C5FD);
        else if (field == EditableField::VocalNote)
            textCol = juce::Colour(0xFF6EE7B7);

        setColour(juce::Label::textColourId, textCol);
        setColour(juce::Label::backgroundWhenEditingColourId, juce::Colour(0xFF0F172A));
        setColour(juce::Label::outlineWhenEditingColourId, juce::Colour(0xFF38BDF8));
        setColour(juce::Label::textWhenEditingColourId, juce::Colours::white);

        onTextChange = [this] {
            if (suppressNotify || row < 0)
                return;
            owner.updateRowField(row, field, getText());
        };
    }

    void setRowAndContent(int newRow, const juce::String& content)
    {
        row = newRow;
        if (isBeingEdited())
            return;

        suppressNotify = true;
        setText(content, juce::dontSendNotification);
        suppressNotify = false;
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        owner.table.selectRow(row);
        juce::Label::mouseDown(event);
    }

private:
    LyricEditorView& owner;
    EditableField field;
    int row = -1;
    bool suppressNotify = false;
};

class LyricEditorView::GroupComboCell final : public juce::ComboBox
{
public:
    explicit GroupComboCell(LyricEditorView& ownerRef)
        : owner(ownerRef)
    {
        addItem(juce::String::fromUTF8("—"), 1);
        addItem(juce::String::fromUTF8("主唱"), 2);
        addItem(juce::String::fromUTF8("合唱"), 3);
        addItem(juce::String::fromUTF8("男声"), 4);
        addItem(juce::String::fromUTF8("女声"), 5);
        setJustificationType(juce::Justification::centred);

        onChange = [this] {
            if (suppressNotify || row < 0)
                return;
            const auto selectedGroup = static_cast<SingerGroup>(std::clamp(getSelectedId() - 1, 0, 4));
            owner.updateRowGroup(row, selectedGroup);
        };
    }

    void setRowAndGroup(int newRow, SingerGroup group, bool en)
    {
        row = newRow;
        suppressNotify = true;
        if (lastEnglish != en)
        {
            lastEnglish = en;
            clear(juce::dontSendNotification);
            addItem(juce::String::fromUTF8("—"), 1);
            addItem(singerGroupLabel(SingerGroup::Lead, en), 2);
            addItem(singerGroupLabel(SingerGroup::Chorus, en), 3);
            addItem(singerGroupLabel(SingerGroup::Male, en), 4);
            addItem(singerGroupLabel(SingerGroup::Female, en), 5);
        }
        setSelectedId(static_cast<int>(group) + 1, juce::dontSendNotification);
        setColour(juce::ComboBox::textColourId,
                  group == SingerGroup::None
                      ? juce::Colour(0xFF64748B)
                      : singerGroupColour(group, juce::Colour(0xFF38BDF8)));
        suppressNotify = false;
    }

private:
    LyricEditorView& owner;
    int row = -1;
    bool suppressNotify = false;
    bool lastEnglish = false;
};

class LyricEditorView::RowActionCell final : public juce::Component
{
public:
    explicit RowActionCell(LyricEditorView& ownerRef)
        : owner(ownerRef),
          minusBtn("-0.1"),
          plusBtn("+0.1"),
          stampBtn(juce::String::fromUTF8("打点")),
          deleteBtn(juce::String::fromUTF8("删"))
    {
        minusBtn.onClick = [this] { if (row >= 0) owner.nudgeRowTime(row, -0.1); };
        plusBtn.onClick = [this] { if (row >= 0) owner.nudgeRowTime(row, +0.1); };
        stampBtn.setTooltip(juce::String::fromUTF8("将本行时间戳设为当前播放时间"));
        stampBtn.onClick = [this] { if (row >= 0) owner.stampRowToCurrentTime(row); };

        deleteBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF4B1F27));
        deleteBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFFCA5A5));
        deleteBtn.onClick = [this] { if (row >= 0) owner.deleteRow(row); };

        addAndMakeVisible(minusBtn);
        addAndMakeVisible(plusBtn);
        addAndMakeVisible(stampBtn);
        addAndMakeVisible(deleteBtn);
    }

    void setRow(int newRow, bool en)
    {
        row = newRow;
        if (lastEnglish != en)
        {
            lastEnglish = en;
            stampBtn.setButtonText(tr(en, "打点", "Tap"));
            stampBtn.setTooltip(tr(en, "将本行时间戳设为当前播放时间", "Stamp this line to current playhead time"));
            deleteBtn.setButtonText(tr(en, "删", "Del"));
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(3, 4);
        const int gap = 3;
        const int totalW = area.getWidth() - gap * 3;
        const int wSmall = std::max(30, static_cast<int>(static_cast<float>(totalW) * 0.25f));
        const int wDel = std::max(26, static_cast<int>(static_cast<float>(totalW) * 0.20f));

        minusBtn.setBounds(area.removeFromLeft(wSmall));
        area.removeFromLeft(gap);
        plusBtn.setBounds(area.removeFromLeft(wSmall));
        area.removeFromLeft(gap);
        stampBtn.setBounds(area.removeFromLeft(std::max(36, area.getWidth() - wDel - gap)));
        area.removeFromLeft(gap);
        deleteBtn.setBounds(area);
    }

private:
    LyricEditorView& owner;
    int row = -1;
    juce::TextButton minusBtn;
    juce::TextButton plusBtn;
    juce::TextButton stampBtn;
    juce::TextButton deleteBtn;
    bool lastEnglish = false;
};

LyricEditorView::LyricEditorView(std::function<void(LrcDocument)> onDocEdited,
                                 std::function<void()> onRequestExport,
                                 std::function<double()> getCurrentTimeCallback)
    : onDocumentEdited(std::move(onDocEdited)),
      onExportRequested(std::move(onRequestExport)),
      getCurrentPlayTime(std::move(getCurrentTimeCallback)),
      addRowBtn(juce::String::fromUTF8("+ 新增行")),
      insertAtNowBtn(juce::String::fromUTF8("+ 当前时间插行")),
      sortBtn(juce::String::fromUTF8("按时间排序")),
      exportBtn(juce::String::fromUTF8("导出 .lrc")),
      table("LyricTable", this)
{
    addRowBtn.onClick = [this] { addNewRow(false); };
    insertAtNowBtn.onClick = [this] { addNewRow(true); };
    sortBtn.onClick = [this] { sortDocumentByTime(); };
    exportBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF164E63));
    exportBtn.onClick = [this] {
        if (onExportRequested)
            onExportRequested();
    };

    hintLabel.setText(juce::String::fromUTF8("双击改词/改段落/加批注  ·  行内输入 ∨ 可标记换气点"), juce::dontSendNotification);
    hintLabel.setJustificationType(juce::Justification::centredRight);
    hintLabel.setFont(makeStudioFont(12.0f, false));
    hintLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));

    addAndMakeVisible(addRowBtn);
    addAndMakeVisible(insertAtNowBtn);
    addAndMakeVisible(sortBtn);
    addAndMakeVisible(exportBtn);
    addAndMakeVisible(hintLabel);

    table.setRowHeight(34);
    table.setHeaderHeight(30);
    table.setOutlineThickness(1);
    table.setColour(juce::ListBox::outlineColourId, juce::Colour(0xFF232C3C));

    auto& header = table.getHeader();
    header.addColumn("#", kIndexCol, 38, 34, 52, juce::TableHeaderComponent::notResizableOrSortable);
    header.addColumn(juce::String::fromUTF8("时间戳"), kTimeCol, 102, 88, 140, juce::TableHeaderComponent::notSortable);
    header.addColumn(juce::String::fromUTF8("段落"), kSectionCol, 74, 58, 120, juce::TableHeaderComponent::notSortable);
    header.addColumn(juce::String::fromUTF8("分组"), kGroupCol, 72, 62, 100, juce::TableHeaderComponent::notSortable);
    header.addColumn(juce::String::fromUTF8("歌词内容 (双击修改)"), kTextCol, 280, 140, 2000, juce::TableHeaderComponent::notSortable);
    header.addColumn(juce::String::fromUTF8("唱法批注"), kNoteCol, 118, 80, 220, juce::TableHeaderComponent::notSortable);
    header.addColumn(juce::String::fromUTF8("微调与操作"), kActionsCol, 178, 156, 230, juce::TableHeaderComponent::notSortable);
    header.setStretchToFitActive(true);

    addAndMakeVisible(table);
    applyLocalizedText();
}

void LyricEditorView::setEnglish(bool en)
{
    isEnglish = en;
    applyLocalizedText();
    table.updateContent();
    table.repaint();
}

void LyricEditorView::applyLocalizedText()
{
    addRowBtn.setButtonText(tr(isEnglish, "+ 新增行", "+ Add Line"));
    insertAtNowBtn.setButtonText(tr(isEnglish, "+ 当前时间插行", "+ Insert Now"));
    sortBtn.setButtonText(tr(isEnglish, "按时间排序", "Sort Time"));
    exportBtn.setButtonText(tr(isEnglish, "导出 .lrc", "Export"));
    hintLabel.setText(tr(isEnglish,
                         "双击改词/改段落/加批注  ·  行内输入 ∨ 可标记换气点",
                         "Double-click to edit · Type ∨ inline for breath cue"),
                      juce::dontSendNotification);

    auto& header = table.getHeader();
    header.setColumnName(kTimeCol, tr(isEnglish, "时间戳", "Time"));
    header.setColumnName(kSectionCol, tr(isEnglish, "段落", "Section"));
    header.setColumnName(kGroupCol, tr(isEnglish, "分组", "Role"));
    header.setColumnName(kTextCol, tr(isEnglish, "歌词内容 (双击修改)", "Lyric Text (Double-Click)"));
    header.setColumnName(kNoteCol, tr(isEnglish, "唱法批注", "Vocal Note"));
    header.setColumnName(kActionsCol, tr(isEnglish, "微调与操作", "Nudge & Actions"));
}

void LyricEditorView::setDocument(const LrcDocument& doc)
{
    document = doc;
    table.updateContent();
    table.repaint();
}

void LyricEditorView::setActivePlayRow(int rawRowIndex)
{
    if (activePlayRow != rawRowIndex)
    {
        activePlayRow = rawRowIndex;
        table.repaint();
    }
}

void LyricEditorView::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF0C1018));
}

void LyricEditorView::resized()
{
    auto area = getLocalBounds().reduced(12, 10);

    auto bar = area.removeFromTop(30);
    addRowBtn.setBounds(bar.removeFromLeft(82));
    bar.removeFromLeft(6);
    insertAtNowBtn.setBounds(bar.removeFromLeft(114));
    bar.removeFromLeft(6);
    sortBtn.setBounds(bar.removeFromLeft(86));
    bar.removeFromLeft(6);
    exportBtn.setBounds(bar.removeFromLeft(84));
    bar.removeFromLeft(10);
    hintLabel.setBounds(bar);

    area.removeFromTop(8);
    table.setBounds(area);

    const int fixedCols = 38 + 102 + 74 + 72 + 118 + 178 + 18;
    const int textColW = std::max(160, area.getWidth() - fixedCols);
    table.getHeader().setColumnWidth(kTextCol, textColW);
}

int LyricEditorView::getNumRows()
{
    return static_cast<int>(document.lines.size());
}

void LyricEditorView::paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected)
{
    if (rowNumber == activePlayRow)
        g.fillAll(juce::Colour(0xFF1A3352));
    else if (rowIsSelected)
        g.fillAll(juce::Colour(0xFF1E293B));
    else
        g.fillAll((rowNumber % 2 == 0) ? juce::Colour(0xFF101520) : juce::Colour(0xFF141B27));

    g.setColour(juce::Colour(0xFF1E293B));
    g.drawHorizontalLine(height - 1, 0.0f, static_cast<float>(width));
}

void LyricEditorView::paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool)
{
    if (columnId != kIndexCol)
        return;

    if (rowNumber == activePlayRow)
    {
        g.setColour(juce::Colour(0xFF38BDF8));
        g.fillEllipse(5.0f, static_cast<float>(height) * 0.5f - 3.5f, 7.0f, 7.0f);
    }

    g.setColour(rowNumber == activePlayRow ? juce::Colour(0xFF38BDF8) : juce::Colour(0xFF64748B));
    g.setFont(makeStudioFont(12.0f, rowNumber == activePlayRow));
    g.drawText(juce::String(rowNumber + 1), 12, 0, width - 14, height, juce::Justification::centred, false);
}

juce::Component* LyricEditorView::refreshComponentForCell(int rowNumber, int columnId, bool, juce::Component* existingComponentToUpdate)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(document.lines.size()))
    {
        delete existingComponentToUpdate;
        return nullptr;
    }

    const auto& line = document.lines[static_cast<size_t>(rowNumber)];

    auto makeOrReuseTextCell = [&](EditableField field, const juce::String& content) -> juce::Component* {
        auto* cell = dynamic_cast<EditableTextCell*>(existingComponentToUpdate);
        if (cell == nullptr)
        {
            delete existingComponentToUpdate;
            cell = new EditableTextCell(*this, field);
        }
        cell->setRowAndContent(rowNumber, content);
        return cell;
    };

    if (columnId == kTimeCol)
    {
        const auto timeStr = line.hasTimestamp ? LrcParser::formatTimestamp(line.timeSeconds, true) : juce::String("--:--.---");
        return makeOrReuseTextCell(EditableField::Timestamp, timeStr);
    }
    if (columnId == kSectionCol)
        return makeOrReuseTextCell(EditableField::Section, line.section);
    if (columnId == kTextCol)
        return makeOrReuseTextCell(EditableField::LyricText, line.text);
    if (columnId == kNoteCol)
        return makeOrReuseTextCell(EditableField::VocalNote, line.vocalNote);

    if (columnId == kGroupCol)
    {
        auto* cell = dynamic_cast<GroupComboCell*>(existingComponentToUpdate);
        if (cell == nullptr)
        {
            delete existingComponentToUpdate;
            cell = new GroupComboCell(*this);
        }
        cell->setRowAndGroup(rowNumber, line.group, isEnglish);
        return cell;
    }

    if (columnId == kActionsCol)
    {
        auto* cell = dynamic_cast<RowActionCell*>(existingComponentToUpdate);
        if (cell == nullptr)
        {
            delete existingComponentToUpdate;
            cell = new RowActionCell(*this);
        }
        cell->setRow(rowNumber, isEnglish);
        return cell;
    }

    delete existingComponentToUpdate;
    return nullptr;
}

void LyricEditorView::updateRowField(int rowNumber, EditableField field, const juce::String& newValue)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(document.lines.size()))
        return;

    auto& line = document.lines[static_cast<size_t>(rowNumber)];
    switch (field)
    {
        case EditableField::Timestamp:
        {
            double parsedSec = 0.0;
            if (LrcParser::parseTimestamp(newValue, parsedSec))
            {
                const double oldBase = line.hasTimestamp ? line.timeSeconds : std::max(0.0, parsedSec);
                const double delta = std::max(0.0, parsedSec) - oldBase;
                line.timeSeconds = std::max(0.0, parsedSec);
                line.hasTimestamp = true;
                for (auto& w : line.words)
                {
                    w.startSeconds = std::max(0.0, w.startSeconds + delta);
                    w.endSeconds = std::max(w.startSeconds + 0.02, w.endSeconds + delta);
                }
                commitChanges();
            }
            else
            {
                table.updateContent();
            }
            break;
        }
        case EditableField::Section:
            line.section = newValue.trim();
            commitChanges();
            break;

        case EditableField::LyricText:
            if (line.text != newValue)
            {
                line.text = newValue;
                // 若现场修改了该句词，清空旧的逐字时间以免字数错位（该行自动平滑降级为行级扫色）
                line.words.clear();
                commitChanges();
            }
            break;

        case EditableField::VocalNote:
            line.vocalNote = newValue.trim();
            commitChanges();
            break;
    }
}

void LyricEditorView::updateRowGroup(int rowNumber, SingerGroup group)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(document.lines.size()))
        return;

    document.lines[static_cast<size_t>(rowNumber)].group = group;
    commitChanges();
}

void LyricEditorView::nudgeRowTime(int rowNumber, double deltaSeconds)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(document.lines.size()))
        return;

    auto& line = document.lines[static_cast<size_t>(rowNumber)];
    const double oldT = line.hasTimestamp ? line.timeSeconds : 0.0;
    const double newT = std::max(0.0, oldT + deltaSeconds);
    const double actualDelta = newT - oldT;
    line.timeSeconds = newT;
    line.hasTimestamp = true;
    for (auto& w : line.words)
    {
        w.startSeconds = std::max(0.0, w.startSeconds + actualDelta);
        w.endSeconds = std::max(w.startSeconds + 0.02, w.endSeconds + actualDelta);
    }
    commitChanges();
}

void LyricEditorView::stampRowToCurrentTime(int rowNumber)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(document.lines.size()))
        return;

    auto& line = document.lines[static_cast<size_t>(rowNumber)];
    const double nowSec = getCurrentPlayTime ? std::max(0.0, getCurrentPlayTime()) : 0.0;
    const double delta = line.hasTimestamp ? (nowSec - line.timeSeconds) : 0.0;
    line.timeSeconds = nowSec;
    line.hasTimestamp = true;
    for (auto& w : line.words)
    {
        w.startSeconds = std::max(0.0, w.startSeconds + delta);
        w.endSeconds = std::max(w.startSeconds + 0.02, w.endSeconds + delta);
    }
    commitChanges();
}

void LyricEditorView::deleteRow(int rowNumber)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(document.lines.size()))
        return;

    document.lines.erase(document.lines.begin() + rowNumber);
    commitChanges();
}

void LyricEditorView::addNewRow(bool atCurrentPlayTime)
{
    LyricLine newLine;
    newLine.text = tr(isEnglish, "新歌词行（双击修改）", "New lyric line (double-click to edit)");
    newLine.group = SingerGroup::Lead;

    if (atCurrentPlayTime)
    {
        newLine.timeSeconds = getCurrentPlayTime ? std::max(0.0, getCurrentPlayTime()) : 0.0;
    }
    else
    {
        const int selected = table.getSelectedRow();
        if (selected >= 0 && selected < static_cast<int>(document.lines.size()))
            newLine.timeSeconds = document.lines[static_cast<size_t>(selected)].timeSeconds + 2.5;
        else if (!document.lines.empty())
            newLine.timeSeconds = document.lines.back().timeSeconds + 3.0;
        else
            newLine.timeSeconds = 0.0;
    }

    document.lines.push_back(std::move(newLine));
    LrcParser::sortLines(document.lines);
    commitChanges();
}

void LyricEditorView::sortDocumentByTime()
{
    LrcParser::sortLines(document.lines);
    commitChanges();
}

void LyricEditorView::commitChanges()
{
    LrcParser::sortLines(document.lines);
    table.updateContent();
    table.repaint();

    if (onDocumentEdited)
        onDocumentEdited(document);
}

} // namespace studiolyric
