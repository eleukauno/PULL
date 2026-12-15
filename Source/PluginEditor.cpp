#include "PluginEditor.h"

using namespace juce;

namespace Col
{
    const Colour bg      (0xff0e0b14);
    const Colour panel   (0xff1a1524);
    const Colour line    (0xff2c2440);
    const Colour violet  (0xff8b5cf6);
    const Colour violetL (0xffc4b5fd);
    const Colour text    (0xffece8f5);
    const Colour dim     (0xff8e86a3);
    const Colour bad     (0xffff6b8a);
    const Colour good    (0xff7ee2b8);
}

//==============================================================================
PullAudioProcessorEditor::PullAudioProcessorEditor (PullAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    auto& cs = lnf.getCurrentColourScheme();
    cs.setUIColour (LookAndFeel_V4::ColourScheme::windowBackground, Col::bg);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::widgetBackground, Col::panel);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::menuBackground, Col::panel);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::outline, Col::line);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::defaultText, Col::text);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::defaultFill, Col::violet);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::highlightedText, Colours::white);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::highlightedFill, Col::violet);
    cs.setUIColour (LookAndFeel_V4::ColourScheme::menuText, Col::text);
    lnf.setColourScheme (cs);
    lnf.setColour (TextButton::buttonColourId, Col::panel);
    lnf.setColour (TextButton::buttonOnColourId, Col::violet);
    lnf.setColour (TextButton::textColourOffId, Col::text);
    lnf.setColour (TextButton::textColourOnId, Colours::white);
    lnf.setColour (ComboBox::outlineColourId, Col::line);
    lnf.setColour (TextEditor::backgroundColourId, Col::panel);
    lnf.setColour (TextEditor::outlineColourId, Col::line);
    lnf.setColour (TextEditor::focusedOutlineColourId, Col::violet);
    lnf.setColour (TextEditor::textColourId, Col::text);
    lnf.setColour (ListBox::backgroundColourId, Col::panel);
    lnf.setColour (ListBox::outlineColourId, Col::line);
    lnf.setColour (ScrollBar::thumbColourId, Col::line);
    setLookAndFeel (&lnf);

    urlBox.setTextToShowWhenEmpty ("Link de YouTube, SoundCloud o link directo a .mp3 / .wav", Col::dim);
    urlBox.setFont (FontOptions (15.0f));
    urlBox.setIndents (10, 8);
    urlBox.onReturnKey = [this] { startOrCancel(); };
    addAndMakeVisible (urlBox);

    pasteButton.onClick = [this]
    {
        urlBox.setText (SystemClipboard::getTextFromClipboard().trim(), false);
        urlBox.grabKeyboardFocus();
    };
    addAndMakeVisible (pasteButton);

    for (auto* b : { &mp3Button, &wavButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        addAndMakeVisible (b);
    }
    mp3Button.setConnectedEdges (Button::ConnectedOnRight);
    wavButton.setConnectedEdges (Button::ConnectedOnLeft);
    mp3Button.onClick = [this] { if (mp3Button.getToggleState()) setFormat (Downloader::Format::mp3); };
    wavButton.onClick = [this] { if (wavButton.getToggleState()) setFormat (Downloader::Format::wav); };
    (processor.format == Downloader::Format::wav ? wavButton : mp3Button).setToggleState (true, dontSendNotification);

    downloadButton.setColour (TextButton::buttonColourId, Col::violet);
    downloadButton.onClick = [this] { startOrCancel(); };
    addAndMakeVisible (downloadButton);

    statusLabel.setFont (FontOptions (13.5f));
    statusLabel.setColour (Label::textColourId, Col::dim);
    addAndMakeVisible (statusLabel);

    fileList.setRowHeight (34);
    fileList.setOutlineThickness (1);
    addAndMakeVisible (fileList);

    hintLabel.setText (CharPointer_UTF8 ("Arrastr\xc3\xa1 un archivo a una pista de FL Studio o Ableton  \xc2\xb7  doble clic = ver en carpeta"),
                       dontSendNotification);
    hintLabel.setFont (FontOptions (12.0f));
    hintLabel.setColour (Label::textColourId, Col::dim);
    hintLabel.setJustificationType (Justification::centred);
    addAndMakeVisible (hintLabel);

    folderLabel.setFont (FontOptions (12.5f));
    folderLabel.setColour (Label::textColourId, Col::dim);
    folderLabel.setMinimumHorizontalScale (0.6f);
    addAndMakeVisible (folderLabel);

    folderButton.onClick = [this] { chooseFolder(); };
    addAndMakeVisible (folderButton);

    openButton.onClick = [this]
    {
        auto f = processor.downloader.getFolder();
        f.createDirectory();
        f.startAsProcess();
    };
    addAndMakeVisible (openButton);

    toolsLabel.setFont (FontOptions (12.5f));
    addAndMakeVisible (toolsLabel);

    installButton.onClick = [this] { processor.downloader.startInstallTools(); };
    addAndMakeVisible (installButton);

    setSize (600, 500);
    setResizable (true, true);
    setResizeLimits (480, 420, 1200, 1000);

    refreshTools();
    refreshFileList();
    timerCallback();
    startTimerHz (15);
}

PullAudioProcessorEditor::~PullAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void PullAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (Col::bg);

    // Encabezado
    auto header = getLocalBounds().removeFromTop (58).reduced (18, 0);
    g.setColour (Col::text);
    g.setFont (FontOptions (30.0f, Font::bold));
    g.drawText ("PULL", header, Justification::centredLeft);

    g.setColour (Col::violetL);
    g.setFont (FontOptions (13.0f));
    g.drawText (CharPointer_UTF8 ("111 \xc2\xb7 descargador de audio"), header.withTrimmedLeft (92),
                Justification::centredLeft);

    // Barra de progreso
    if (! progressArea.isEmpty())
    {
        auto r = progressArea.toFloat();
        g.setColour (Col::panel);
        g.fillRoundedRectangle (r, 3.0f);

        if (lastStatus.busy && lastStatus.progress < 0.0)
        {
            // Indeterminado: bloque que va y viene
            const double t = (Time::getMillisecondCounter() % 1400) / 1400.0;
            const float w = r.getWidth() * 0.25f;
            const float x = r.getX() + (float) (0.5 - 0.5 * std::cos (t * MathConstants<double>::twoPi)) * (r.getWidth() - w);
            g.setColour (Col::violet);
            g.fillRoundedRectangle ({ x, r.getY(), w, r.getHeight() }, 3.0f);
        }
        else if (lastStatus.progress > 0.0)
        {
            g.setColour (lastStatus.error ? Col::bad : Col::violet);
            g.fillRoundedRectangle (r.withWidth (r.getWidth() * (float) jmin (1.0, lastStatus.progress)), 3.0f);
        }
    }

    g.setColour (Col::line);
    g.drawHorizontalLine (getHeight() - 84, 18.0f, (float) getWidth() - 18.0f);
}

void PullAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    area.removeFromTop (58);

    auto row = area.removeFromTop (40);
    pasteButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (8);
    urlBox.setBounds (row);

    area.removeFromTop (10);
    row = area.removeFromTop (36);
    mp3Button.setBounds (row.removeFromLeft (64));
    wavButton.setBounds (row.removeFromLeft (64));
    row.removeFromLeft (10);
    downloadButton.setBounds (row);

    area.removeFromTop (10);
    progressArea = area.removeFromTop (6);
    area.removeFromTop (4);
    statusLabel.setBounds (area.removeFromTop (24));

    // Pie
    auto footer = area.removeFromBottom (84);
    footer.removeFromTop (12);
    auto f1 = footer.removeFromTop (28);
    openButton.setBounds (f1.removeFromRight (64));
    f1.removeFromRight (6);
    folderButton.setBounds (f1.removeFromRight (90));
    folderLabel.setBounds (f1);
    footer.removeFromTop (6);
    auto f2 = footer.removeFromTop (28);
    installButton.setBounds (f2.removeFromRight (160));
    toolsLabel.setBounds (f2);

    hintLabel.setBounds (area.removeFromBottom (24));
    area.removeFromTop (6);
    fileList.setBounds (area.withTrimmedBottom (4));
}

//==============================================================================
void PullAudioProcessorEditor::timerCallback()
{
    const auto st = processor.downloader.getStatus();
    const bool wasBusy = lastStatus.busy;
    lastStatus = st;

    statusLabel.setText (st.text, dontSendNotification);
    statusLabel.setColour (Label::textColourId,
                           st.error ? Col::bad : (! st.busy && st.finishedCount > 0 ? Col::good : Col::dim));

    downloadButton.setButtonText (st.busy ? "CANCELAR" : "DESCARGAR");
    installButton.setEnabled (! st.busy);

    folderLabel.setText (processor.downloader.getFolder().getFullPathName(), dontSendNotification);

    if (st.finishedCount != lastFinished)
    {
        lastFinished = st.finishedCount;
        refreshFileList();

        if (st.lastFile.existsAsFile())
        {
            auto idx = files.indexOf (st.lastFile);
            if (idx >= 0)
                fileList.selectRow (idx);
        }
    }

    if (wasBusy && ! st.busy)
    {
        refreshTools();
        if (! st.error)
            urlBox.clear();
    }

    if (++ticks % 45 == 0)   // cada 3 s miro si cambió la carpeta
        refreshFileList();

    repaint (progressArea.expanded (2));
}

void PullAudioProcessorEditor::startOrCancel()
{
    auto& d = processor.downloader;
    if (d.getStatus().busy)
        d.cancel();
    else
        d.startDownload (urlBox.getText(), processor.format);
}

void PullAudioProcessorEditor::setFormat (Downloader::Format f)
{
    processor.format = f;
}

void PullAudioProcessorEditor::refreshTools()
{
    auto& d = processor.downloader;
    const bool yt = d.findYtDlp().existsAsFile();
    const bool ff = d.findFfmpeg().existsAsFile();

    const String ok  (CharPointer_UTF8 ("\xe2\x9c\x93"));
    const String bad (CharPointer_UTF8 ("\xe2\x9c\x97"));

    String t;
    t << "yt-dlp " << (yt ? ok : bad) << "   ffmpeg " << (ff ? ok : bad);
    if (! (yt && ff))
        t << "   (necesarias para YouTube / SoundCloud)";

    toolsLabel.setText (t, dontSendNotification);
    toolsLabel.setColour (Label::textColourId, yt && ff ? Col::good : Col::dim);
    installButton.setButtonText (yt && ff ? "Actualizar herramientas" : "Instalar herramientas");
}

void PullAudioProcessorEditor::refreshFileList()
{
    Array<File> found;
    auto folder = processor.downloader.getFolder();

    if (folder.isDirectory())
        for (auto& f : folder.findChildFiles (File::findFiles, false))
            if (Downloader::isAudioFile (f))
                found.add (f);

    std::sort (found.begin(), found.end(), [] (const File& a, const File& b)
    {
        return a.getLastModificationTime() > b.getLastModificationTime();
    });

    if (found != files)
    {
        auto selected = files[fileList.getSelectedRow()];
        files = found;
        fileList.updateContent();
        fileList.selectRow (files.indexOf (selected), true, true);
        fileList.repaint();
    }
}

void PullAudioProcessorEditor::chooseFolder()
{
    chooser = std::make_unique<FileChooser> ("Carpeta de descargas", processor.downloader.getFolder());
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                          [this] (const FileChooser& fc)
                          {
                              auto r = fc.getResult();
                              if (r.isDirectory())
                              {
                                  processor.downloader.setFolder (r);
                                  refreshFileList();
                              }
                          });
}

Component* PullAudioProcessorEditor::refreshComponentForRow (int row, bool selected, Component* existing)
{
    auto* comp = dynamic_cast<FileRow*> (existing);
    if (comp == nullptr)
    {
        delete existing;
        comp = new FileRow (*this);
    }

    comp->update (row < files.size() ? files[row] : File(), row, selected);
    return comp;
}

//==============================================================================
void PullAudioProcessorEditor::FileRow::update (const File& f, int row, bool selected)
{
    file = f;
    rowNumber = row;
    isSelected = selected;
    setMouseCursor (file.existsAsFile() ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
    repaint();
}

void PullAudioProcessorEditor::FileRow::paint (Graphics& g)
{
    if (file == File())
        return;

    auto r = getLocalBounds().reduced (4, 2);

    if (isSelected)
    {
        g.setColour (Col::violet.withAlpha (0.25f));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
    }
    else if (isMouseOver())
    {
        g.setColour (Col::line.withAlpha (0.6f));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
    }

    r.reduce (8, 0);

    // Etiqueta de formato
    auto badge = r.removeFromLeft (42).withSizeKeepingCentre (40, 18);
    g.setColour (file.hasFileExtension ("wav") ? Col::violet : Col::violet.withAlpha (0.45f));
    g.fillRoundedRectangle (badge.toFloat(), 3.0f);
    g.setColour (Colours::white);
    g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText (file.getFileExtension().substring (1).toUpperCase(), badge, Justification::centred);

    r.removeFromLeft (8);
    g.setColour (Col::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText (File::descriptionOfSizeInBytes (file.getSize()), r.removeFromRight (70), Justification::centredRight);

    g.setColour (Col::text);
    g.setFont (FontOptions (14.0f));
    g.drawFittedText (file.getFileNameWithoutExtension(), r, Justification::centredLeft, 1, 0.8f);
}

void PullAudioProcessorEditor::FileRow::mouseDown (const MouseEvent& e)
{
    dragging = false;
    owner.fileList.selectRowsBasedOnModifierKeys (rowNumber, e.mods, false);
}

void PullAudioProcessorEditor::FileRow::mouseDrag (const MouseEvent& e)
{
    if (dragging || ! file.existsAsFile() || e.getDistanceFromDragStart() < 5)
        return;

    dragging = true;
    DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

void PullAudioProcessorEditor::FileRow::mouseUp (const MouseEvent&)
{
    dragging = false;
}

void PullAudioProcessorEditor::FileRow::mouseDoubleClick (const MouseEvent&)
{
    if (file.existsAsFile())
        file.revealToUser();
}
