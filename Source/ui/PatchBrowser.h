// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - patch library browser: search, load, rename and delete.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PresetManager.h"
#include "RackPanel.h"

namespace saturn::ui
{

class PatchBrowser : public juce::Component,
                     public juce::FileDragAndDropTarget,
                     private juce::ListBoxModel
{
public:
    explicit PatchBrowser (PresetManager& presets);

    // Called when a patch should be loaded into the panel's current part.
    std::function<void (int libraryIndex)> onLoad;
    std::function<void()> onClose;
    // Called after a rename or delete so the panel can refresh its display.
    std::function<void()> onLibraryChanged;

    void open (int part);
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // Drop Encore JP8MK .syx dumps onto the browser to import them.
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

private:
    int getNumRows() override { return filtered.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void returnKeyPressed (int lastRowSelected) override;

    int selectedLibraryIndex() const;
    void updateButtons();
    void loadSelected();
    void renameSelected();
    void deleteSelected();
    void showMessage (const juce::String& text);
    void importFiles (const juce::Array<juce::File>& files);
    void chooseImportFile();

    PresetManager& presets;
    int part = 0;
    juce::Array<int> filtered;   // library indices shown, in order

    juce::TextEditor search;
    juce::ListBox list { "patches", this };
    PanelButton loadButton { "LOAD" }, renameButton { "RENAME" }, deleteButton { "DELETE" },
                folderButton { "SHOW FOLDER" }, importButton { "IMPORT .SYX" }, closeButton { "CLOSE" };
    juce::String message;
    bool dragOver = false;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchBrowser)
};

} // namespace saturn::ui
