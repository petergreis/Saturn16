#include "PluginEditor.h"

//==============================================================================
ParameterPage::ParameterPage (juce::AudioProcessorValueTreeState& state, const juce::StringArray& ids)
{
    for (const auto& id : ids)
    {
        auto* param = state.getParameter (id);
        if (param == nullptr)
            continue;

        auto row = std::make_unique<Row>();
        row->label = std::make_unique<juce::Label> (id, param->getName (64));
        row->label->setJustificationType (juce::Justification::centredRight);
        row->label->setFont (juce::FontOptions (13.0f));
        addAndMakeVisible (*row->label);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            auto box = std::make_unique<juce::ComboBox>();
            box->addItemList (choice->choices, 1);
            row->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *box);
            row->control = std::move (box);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            auto button = std::make_unique<juce::ToggleButton>();
            row->buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, *button);
            row->control = std::move (button);
        }
        else
        {
            auto slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
            row->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *slider);
            row->control = std::move (slider);
        }

        addAndMakeVisible (*row->control);
        rows.push_back (std::move (row));
    }
}

int ParameterPage::getIdealHeight (int width) const
{
    const int columns = juce::jmax (1, width / (2 * kCellWidth));
    const int perColumn = ((int) rows.size() + columns - 1) / columns;
    return perColumn * kRowHeight + 16;
}

void ParameterPage::resized()
{
    const int columns = juce::jmax (1, getWidth() / (2 * kCellWidth));
    const int perColumn = ((int) rows.size() + columns - 1) / columns;
    const int columnWidth = getWidth() / columns;

    for (int i = 0; i < (int) rows.size(); ++i)
    {
        const int col = i / perColumn;
        const int row = i % perColumn;
        juce::Rectangle<int> cell (col * columnWidth, 8 + row * kRowHeight, columnWidth, kRowHeight);
        auto labelArea = cell.removeFromLeft (columnWidth * 2 / 5).reduced (4, 2);
        rows[(size_t) i]->label->setBounds (labelArea);
        rows[(size_t) i]->control->setBounds (cell.reduced (4, 3));
    }
}

//==============================================================================
Saturn16Editor::Saturn16Editor (Saturn16Processor& p)
    : AudioProcessorEditor (p),
      processor (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    const char* prefixes[2] = { "u_", "l_" };
    const char* tabNames[3] = { "Upper", "Lower", "Global" };

    for (int page = 0; page < 3; ++page)
    {
        juce::StringArray ids;
        if (page < 2)
        {
            for (const auto& d : saturn::kPartParams)
                ids.add (juce::String (prefixes[page]) + d.id);
        }
        else
        {
            ids.addArray ({ "keyMode", "splitPoint", "drift", "volume" });
        }

        pages[(size_t) page] = std::make_unique<ParameterPage> (p.apvts, ids);
        viewports[(size_t) page] = std::make_unique<juce::Viewport>();
        viewports[(size_t) page]->setViewedComponent (pages[(size_t) page].get(), false);
        viewports[(size_t) page]->setScrollBarsShown (true, false);
        tabs.addTab (tabNames[page], getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
                     viewports[(size_t) page].get(), false);
    }
    addAndMakeVisible (tabs);

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (36);
    keyboard.setKeyWidth (22.0f);
    keyboard.setKeyPressBaseOctave (5); // computer key A = MIDI note 60
    addAndMakeVisible (keyboard);

    hint.setText ("Play with the mouse, or click the keyboard and use your computer keys "
                  "(A W S E D F T G Y H U J K = C4 to C5).", juce::dontSendNotification);
    hint.setFont (juce::FontOptions (12.0f));
    hint.setColour (juce::Label::textColourId, juce::Colours::grey);
    addAndMakeVisible (hint);

    setResizable (true, true);
    setResizeLimits (640, 420, 2000, 1400);
    setSize (980, 640);

    // Let the on-screen keyboard receive computer-keyboard input straight away.
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::MidiKeyboardComponent> (&keyboard)]
    {
        if (safe != nullptr && safe->isShowing())
            safe->grabKeyboardFocus();
    });
}

void Saturn16Editor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("SATURN 16", 12, 6, 200, 28, juce::Justification::centredLeft);
}

void Saturn16Editor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (36);

    auto bottom = area.removeFromBottom (110);
    hint.setBounds (bottom.removeFromTop (20).reduced (8, 0));
    keyboard.setBounds (bottom.reduced (8, 4));

    tabs.setBounds (area.reduced (8, 0));

    const int pageWidth = juce::jmax (100, tabs.getWidth() - 20);
    for (auto& page : pages)
        page->setSize (pageWidth, page->getIdealHeight (pageWidth));
}
