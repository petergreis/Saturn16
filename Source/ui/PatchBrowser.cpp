// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PatchBrowser.h"

namespace saturn::ui
{

PatchBrowser::PatchBrowser (PresetManager& p) : presets (p)
{
    search.setTextToShowWhenEmpty ("Search patches", Colours::legendDim);
    search.setFont (juce::FontOptions (14.0f));
    search.setColour (juce::TextEditor::backgroundColourId, Colours::display);
    search.setColour (juce::TextEditor::textColourId, Colours::amber);
    search.setColour (juce::TextEditor::outlineColourId, Colours::rule);
    search.setColour (juce::TextEditor::focusedOutlineColourId, Colours::amber);
    search.setColour (juce::CaretComponent::caretColourId, Colours::amber);
    search.onTextChange = [this] { refresh(); };
    search.onReturnKey = [this] { if (filtered.size() > 0) { list.selectRow (0); loadSelected(); } };
    search.onEscapeKey = [this] { if (onClose) onClose(); };
    addAndMakeVisible (search);

    list.setRowHeight (24);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::black.withAlpha (0.25f));
    list.setColour (juce::ListBox::outlineColourId, Colours::rule);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);

    for (auto* b : { &loadButton, &renameButton, &deleteButton, &folderButton, &importButton, &closeButton })
        addAndMakeVisible (b);
    importButton.onClick = [this] { chooseImportFile(); };
    loadButton.onClick   = [this] { loadSelected(); };
    renameButton.onClick = [this] { renameSelected(); };
    deleteButton.onClick = [this] { deleteSelected(); };
    folderButton.onClick = [this]
    {
        presets.getPatchFolder().createDirectory();
        presets.getPatchFolder().revealToUser();
    };
    closeButton.onClick  = [this] { if (onClose) onClose(); };

    setWantsKeyboardFocus (true);
}

void PatchBrowser::open (int newPart)
{
    part = newPart;
    message = {};
    presets.refreshUserPatches(); // pick up files added outside the plugin
    refresh();

    // Select the part's current patch.
    const int current = presets.getCurrentIndex (part);
    const int row = filtered.indexOf (current);
    if (row >= 0) { list.selectRow (row); list.scrollToEnsureRowIsOnscreen (row); }
    updateButtons();
    search.grabKeyboardFocus();
    repaint();
}

void PatchBrowser::refresh()
{
    const auto query = search.getText().trim();
    filtered.clearQuick();
    for (int i = 0; i < presets.getNumPatches(); ++i)
        if (query.isEmpty() || presets.getPatchName (i).containsIgnoreCase (query))
            filtered.add (i);
    list.updateContent();
    list.repaint();
    updateButtons();
}

int PatchBrowser::selectedLibraryIndex() const
{
    const int row = list.getSelectedRow();
    return (row >= 0 && row < filtered.size()) ? filtered[row] : -1;
}

void PatchBrowser::updateButtons()
{
    const int index = selectedLibraryIndex();
    loadButton.setEnabled (index >= 0);
    const bool user = index >= 0 && ! presets.isFactory (index);
    renameButton.setEnabled (user);
    deleteButton.setEnabled (user);
    for (auto* b : { &loadButton, &renameButton, &deleteButton })
        b->setAlpha (b->isEnabled() ? 1.0f : 0.35f);
}

void PatchBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= filtered.size()) return;
    const int index = filtered[row];
    const bool factory = presets.isFactory (index);
    const bool current = index == presets.getCurrentIndex (part);

    if (selected)
    {
        g.setColour (Colours::amber.withAlpha (0.18f));
        g.fillRect (0, 0, width, height);
        g.setColour (Colours::amber);
        g.fillRect (0, 0, 3, height);
    }
    else if (row % 2 == 1)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRect (0, 0, width, height);
    }

    const juce::String number = factory ? "P" + juce::String (index + 1).paddedLeft ('0', 2) : juce::String ("U");
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::bold)));
    g.setColour (factory ? Colours::legendDim : Colours::amber);
    g.drawText (number, 12, 0, 40, height, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (14.0f, current ? juce::Font::bold : juce::Font::plain));
    g.setColour (current ? Colours::amber : Colours::legend);
    g.drawText (presets.getPatchName (index), 56, 0, width - 200, height, juce::Justification::centredLeft, true);

    g.setFont (legendFont (9.5f));
    g.setColour (Colours::legendDim);
    const juce::String tag = juce::String (factory ? "FACTORY" : "USER") + (current ? "  |  LOADED" : "");
    g.drawText (tag, width - 150, 0, 138, height, juce::Justification::centredRight);
}

void PatchBrowser::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { loadSelected(); }
void PatchBrowser::returnKeyPressed (int) { loadSelected(); }
void PatchBrowser::selectedRowsChanged (int) { updateButtons(); }

bool PatchBrowser::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) { deleteSelected(); return true; }
    return false;
}

void PatchBrowser::loadSelected()
{
    const int index = selectedLibraryIndex();
    if (index < 0) return;
    if (onLoad) onLoad (index);
    list.repaint();
}

void PatchBrowser::showMessage (const juce::String& text)
{
    message = text;
    repaint();
}

void PatchBrowser::renameSelected()
{
    const int index = selectedLibraryIndex();
    if (index < 0 || presets.isFactory (index)) return;

    const auto oldName = presets.getPatchName (index);
    auto* window = new juce::AlertWindow ("Rename Patch", "New name for \"" + oldName + "\":",
                                          juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", oldName);
    window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window, index, oldName] (int result)
    {
        if (result != 1) return;
        const auto newName = window->getTextEditorContents ("name").trim();
        switch (presets.renameUserPatch (index, newName))
        {
            case PresetManager::Result::ok:
            {
                refresh();
                const auto file = presets.getPatchFolder().getChildFile (juce::File::createLegalFileName (newName)
                                                                         + PresetManager::kPatchExtension);
                for (int row = 0; row < filtered.size(); ++row)
                    if (presets.getUserPatchFile (filtered[row]) == file) { list.selectRow (row); break; }
                showMessage ("Renamed \"" + oldName + "\" to \"" + newName + "\"");
                if (onLibraryChanged) onLibraryChanged();
                break;
            }
            case PresetManager::Result::nameTaken:   showMessage ("A patch called \"" + newName + "\" already exists"); break;
            case PresetManager::Result::invalidName: showMessage ("Please enter a name"); break;
            case PresetManager::Result::notUserPatch:
            case PresetManager::Result::fileError:   showMessage ("Could not rename the patch file"); break;
        }
    }), true);
}

void PatchBrowser::deleteSelected()
{
    const int index = selectedLibraryIndex();
    if (index < 0 || presets.isFactory (index)) return;

    const auto name = presets.getPatchName (index);
    auto* window = new juce::AlertWindow ("Delete Patch",
                                          "Delete \"" + name + "\"? The file is moved to the Trash.",
                                          juce::MessageBoxIconType::WarningIcon, this);
    window->addButton ("Delete", 1);
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, index, name] (int result)
    {
        if (result != 1) return;
        if (presets.deleteUserPatch (index) == PresetManager::Result::ok)
        {
            const int row = list.getSelectedRow();
            refresh();
            list.selectRow (juce::jmin (row, filtered.size() - 1));
            showMessage ("Moved \"" + name + "\" to the Trash");
            if (onLibraryChanged) onLibraryChanged();
        }
        else
        {
            showMessage ("Could not delete the patch file");
        }
    }), true);
}

bool PatchBrowser::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".syx")) return true;
    return false;
}

void PatchBrowser::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    juce::Array<juce::File> dropped;
    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".syx")) dropped.add (juce::File (f));
    importFiles (dropped);
}

void PatchBrowser::chooseImportFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Import Jupiter-8 patches (Encore .syx)",
                                                   juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.syx");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                          | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc) { importFiles (fc.getResults()); });
}

void PatchBrowser::importFiles (const juce::Array<juce::File>& files)
{
    if (files.isEmpty()) { repaint(); return; }
    int total = 0;
    juce::StringArray rejected;
    for (const auto& f : files)
    {
        const int n = presets.importEncoreSysex (f);
        if (n > 0) total += n; else rejected.add (f.getFileName());
    }
    refresh();
    if (onLibraryChanged) onLibraryChanged();

    juce::String text;
    if (total > 0) text << "Imported " << total << " Jupiter-8 patch" << (total == 1 ? "" : "es");
    if (rejected.size() > 0)
        text << (text.isEmpty() ? "" : "  |  ") << "Not an Encore JP-8 dump: " << rejected.joinIntoString (", ");
    if (total > 0 && files.size() == 1)
        search.setText (juce::File::createLegalFileName (files[0].getFileNameWithoutExtension()).trim(), true);
    showMessage (text);
}

void PatchBrowser::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0.0f, 4.0f), 6.0f);
    g.setGradientFill (juce::ColourGradient (Colours::faceTop, 0.0f, 0.0f, Colours::faceBottom, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Colours::rule);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    g.setColour (Colours::legend);
    g.setFont (legendFont (14.0f));
    g.drawText ("PATCH LIBRARY", 18, 10, 300, 26, juce::Justification::centredLeft);
    g.setColour (Colours::legendDim);
    g.setFont (legendFont (10.5f));
    g.drawText (juce::String ("LOADS INTO ") + (part == 0 ? "UPPER" : "LOWER") + "  |  "
                + juce::String (presets.getNumPatches()) + " PATCHES",
                200, 10, 400, 26, juce::Justification::centredLeft);
    g.setColour (Colours::amber);
    g.fillRect (18.0f, 38.0f, r.getWidth() - 36.0f, 2.0f);

    if (dragOver)
    {
        g.setColour (Colours::amber.withAlpha (0.12f));
        g.fillRoundedRectangle (r.reduced (4.0f), 6.0f);
        g.setColour (Colours::amber);
        g.drawRoundedRectangle (r.reduced (4.0f), 6.0f, 2.0f);
        g.setFont (legendFont (14.0f));
        g.drawText ("DROP AN ENCORE JUPITER-8 .SYX DUMP TO IMPORT IT", getLocalBounds(), juce::Justification::centred);
    }

    if (message.isNotEmpty())
    {
        g.setColour (Colours::amber);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (message, 18, getHeight() - 38, getWidth() - 680, 28, juce::Justification::centredLeft, true);
    }
}

void PatchBrowser::resized()
{
    auto r = getLocalBounds().reduced (18, 0);
    r.removeFromTop (48);
    search.setBounds (r.removeFromTop (30));
    r.removeFromTop (8);
    auto buttons = r.removeFromBottom (42).withTrimmedTop (10);
    list.setBounds (r);

    closeButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    deleteButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    renameButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    loadButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    folderButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (8);
    importButton.setBounds (buttons.removeFromRight (110));
}

} // namespace saturn::ui
