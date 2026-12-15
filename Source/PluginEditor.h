#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class PullAudioProcessorEditor : public juce::AudioProcessorEditor,
                                 private juce::Timer,
                                 private juce::ListBoxModel
{
public:
    explicit PullAudioProcessorEditor (PullAudioProcessor&);
    ~PullAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Fila de la lista: se puede arrastrar al DAW
    class FileRow : public juce::Component
    {
    public:
        explicit FileRow (PullAudioProcessorEditor& o) : owner (o) {}
        void update (const juce::File& f, int row, bool selected);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    private:
        PullAudioProcessorEditor& owner;
        juce::File file;
        int rowNumber = -1;
        bool isSelected = false;
        bool dragging = false;
    };

    // ListBoxModel
    int getNumRows() override { return files.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int row, bool selected, juce::Component* existing) override;

    void timerCallback() override;
    void startOrCancel();
    void refreshFileList();
    void refreshTools();
    void chooseFolder();
    void setFormat (Downloader::Format f);

    PullAudioProcessor& processor;
    juce::LookAndFeel_V4 lnf;

    juce::TextEditor urlBox;
    juce::TextButton pasteButton { "Pegar" };
    juce::TextButton mp3Button { "MP3" }, wavButton { "WAV" };
    juce::TextButton downloadButton { "DESCARGAR" };
    juce::Label statusLabel;
    juce::ListBox fileList { "files", this };
    juce::Label hintLabel;
    juce::Label folderLabel;
    juce::TextButton folderButton { "Carpeta..." }, openButton { "Abrir" };
    juce::Label toolsLabel;
    juce::TextButton installButton { "Instalar herramientas" };

    juce::Rectangle<int> progressArea;
    juce::Array<juce::File> files;
    std::unique_ptr<juce::FileChooser> chooser;

    Downloader::Status lastStatus;
    int lastFinished = -1;
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PullAudioProcessorEditor)
};
