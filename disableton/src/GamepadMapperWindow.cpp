// The Controller Buttons window: one row per button, each with a list of actions.
#include <juce_gui_basics/juce_gui_basics.h>

#include "disableton/GamepadMapper.hpp"

namespace disableton::gamepad {

namespace {

class ButtonMapperContent final : public juce::Component {
  public:
    ButtonMapperContent() : map_(currentButtonMap()) {
        for (const auto& button : kButtons) {
            auto& row = rows_.emplace_back(std::make_unique<Row>());
            row->label.setText(button.name, juce::dontSendNotification);
            int itemId = 1;
            for (const auto& info : kActions)
                row->choice.addItem(info.name, itemId++);
            row->choice.setSelectedItemIndex(indexOf(map_.actionFor(button)),
                                              juce::dontSendNotification);
            row->choice.onChange = [this, &button, &choice = row->choice] {
                map_.set(button, kActions[static_cast<size_t>(choice.getSelectedItemIndex())].action);
                applyButtonMap(map_);
            };
            list_.addAndMakeVisible(row->label);
            list_.addAndMakeVisible(row->choice);
        }
        viewport_.setViewedComponent(&list_, false);
        viewport_.setScrollBarsShown(true, false);
        addAndMakeVisible(viewport_);

        reset_.setButtonText("Reset to defaults");
        reset_.onClick = [this] {
            map_.reset();
            applyButtonMap(map_);
            for (size_t i = 0; i < kButtons.size(); ++i)
                rows_[i]->choice.setSelectedItemIndex(indexOf(map_.actionFor(kButtons[i])),
                                                      juce::dontSendNotification);
        };
        addAndMakeVisible(reset_);

        note_.setText("MIDI buttons and drum pads arrive on the \"Game Controller\" input; use MIDI "
                      "Learn to link them. Normal keys go to the app as usual.",
                      juce::dontSendNotification);
        addAndMakeVisible(note_);
        setSize(560, 560);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(12);
        reset_.setBounds(area.removeFromBottom(36).removeFromRight(180));
        area.removeFromBottom(8);
        note_.setBounds(area.removeFromBottom(44));
        viewport_.setBounds(area);

        constexpr int rowHeight = 40;
        const int width = area.getWidth() - viewport_.getScrollBarThickness();
        list_.setSize(width, rowHeight * static_cast<int>(rows_.size()));
        int y = 0;
        for (auto& row : rows_) {
            juce::Rectangle<int> r(0, y, width, rowHeight);
            row->label.setBounds(r.removeFromLeft(width * 2 / 5).reduced(2));
            row->choice.setBounds(r.reduced(2, 4));
            y += rowHeight;
        }
    }

  private:
    struct Row {
        juce::Label label;
        juce::ComboBox choice;
    };

    static int indexOf(Action action) {
        for (size_t i = 0; i < kActions.size(); ++i)
            if (kActions[i].action == action)
                return static_cast<int>(i);
        return 0;
    }

    ButtonMap map_;
    std::vector<std::unique_ptr<Row>> rows_;
    juce::Component list_;
    juce::Viewport viewport_;
    juce::TextButton reset_;
    juce::Label note_;
};

}  // namespace

void showButtonMapper() {
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(new ButtonMapperContent());
    options.dialogTitle = "Controller Buttons";
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    options.launchAsync();
}

}  // namespace disableton::gamepad
