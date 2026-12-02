#include "PluginEditor.h"
#include "BinaryData.h"

static const juce::Colour kGreen  (0xff39ff14);
static const juce::Colour kRed    (0xffe53935);
static const juce::Colour kDark   (0xff0b0f0b);

Y2PrimateEditor::Y2PrimateEditor (Y2PrimateProcessor& p)
    : AudioProcessorEditor (&p), juce::Thread ("Y2PRIMATE download"), proc (p)
{
    logo     = juce::ImageCache::getFromMemory (Y2Assets::logo_y2_png,  Y2Assets::logo_y2_pngSize);
    banner   = juce::ImageCache::getFromMemory (Y2Assets::banner_png,   Y2Assets::banner_pngSize);
    passport = juce::ImageCache::getFromMemory (Y2Assets::passport_jpg, Y2Assets::passport_jpgSize);
    vnzla    = juce::ImageCache::getFromMemory (Y2Assets::vnzla_png,    Y2Assets::vnzla_pngSize);

    linkBox.setTextToShowWhenEmpty ("Pega el link de YouTube aqui...", juce::Colours::grey);
    linkBox.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.75f));
    linkBox.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    linkBox.setColour (juce::TextEditor::outlineColourId, kGreen);
    linkBox.setColour (juce::TextEditor::focusedOutlineColourId, kGreen);
    linkBox.setFont (juce::FontOptions (16.0f));
    addAndMakeVisible (linkBox);

    for (auto* b : { &downloadBtn, &pasteBtn, &folderBtn })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::black.withAlpha (0.8f));
        b->setColour (juce::TextButton::textColourOffId, kGreen);
        addAndMakeVisible (b);
    }
    downloadBtn.setColour (juce::TextButton::buttonColourId, kRed);
    downloadBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    pasteBtn.onClick = [this] { linkBox.setText (juce::SystemClipboard::getTextFromClipboard().trim()); };
    downloadBtn.onClick = [this] { startDownload(); };
    folderBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carpeta de descarga", juce::File (proc.outputFolder));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f.isDirectory())
                {
                    proc.outputFolder = f.getFullPathName();
                    folderLabel.setText (proc.outputFolder, juce::dontSendNotification);
                }
            });
    };

    statusLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    statusLabel.setJustificationType (juce::Justification::centred);
    statusLabel.setText ("Listo. Vamos a trabajar MANO", juce::dontSendNotification);
    addAndMakeVisible (statusLabel);

    folderLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    folderLabel.setFont (juce::FontOptions (12.0f));
    folderLabel.setText (proc.outputFolder, juce::dontSendNotification);
    addAndMakeVisible (folderLabel);

    bar.setColour (juce::ProgressBar::foregroundColourId, kGreen);
    bar.setColour (juce::ProgressBar::backgroundColourId, juce::Colours::black);
    addAndMakeVisible (bar);

    setSize (560, 420);
}

Y2PrimateEditor::~Y2PrimateEditor()
{
    stopThread (3000);
}

void Y2PrimateEditor::paint (juce::Graphics& g)
{
    g.fillAll (kDark);

    // Fondo: banner verde FL, oscurecido para que se lea la UI
    if (banner.isValid())
    {
        g.drawImage (banner, getLocalBounds().toFloat(),
                     juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::centred);
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
    }

    // Logo arriba a la izquierda
    if (logo.isValid())
        g.drawImage (logo, juce::Rectangle<float> (14.0f, 10.0f, 90.0f, 90.0f),
                     juce::RectanglePlacement::centred);

    // Titulo
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("Y2PRIMATE", 115, 18, 340, 44, juce::Justification::left);
    g.setColour (kGreen);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("by kddezis", 118, 60, 200, 20, juce::Justification::left);

    // Badges abajo a la derecha: VNZLA + pasaporte
    auto b = getLocalBounds().reduced (14);
    if (vnzla.isValid())
        g.drawImage (vnzla, juce::Rectangle<float> ((float) b.getRight() - 150, (float) b.getBottom() - 64, 64, 64),
                     juce::RectanglePlacement::centred);
    if (passport.isValid())
        g.drawImage (passport, juce::Rectangle<float> ((float) b.getRight() - 70, (float) b.getBottom() - 82, 58, 82),
                     juce::RectanglePlacement::centred);
}

void Y2PrimateEditor::resized()
{
    auto r = getLocalBounds().reduced (20);
    r.removeFromTop (100);

    auto row = r.removeFromTop (38);
    pasteBtn.setBounds (row.removeFromRight (80));
    row.removeFromRight (8);
    linkBox.setBounds (row);

    r.removeFromTop (12);
    downloadBtn.setBounds (r.removeFromTop (48));

    r.removeFromTop (12);
    bar.setBounds (r.removeFromTop (22));

    r.removeFromTop (6);
    statusLabel.setBounds (r.removeFromTop (24));

    r.removeFromTop (8);
    auto fr = r.removeFromTop (28);
    folderBtn.setBounds (fr.removeFromLeft (90));
    folderLabel.setBounds (fr.reduced (6, 0));
}

void Y2PrimateEditor::setStatus (const juce::String& text, float p)
{
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Y2PrimateEditor> (this), text, p]
    {
        if (safe == nullptr) return;
        safe->statusLabel.setText (text, juce::dontSendNotification);
        if (p >= 0.0f) safe->progress = (double) p;
    });
}

juce::File Y2PrimateEditor::findTool (const juce::String& name) const
{
   #if JUCE_WINDOWS
    const auto exe = name + ".exe";
   #else
    const auto exe = name;
   #endif
    auto here = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    juce::File candidates[] = {
        here.getChildFile ("tools").getChildFile (exe),
        here.getChildFile (exe),
        juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Y2PRIMATE").getChildFile (exe)
    };
    for (auto& c : candidates)
        if (c.existsAsFile()) return c;
    return {}; // se usara el PATH
}

void Y2PrimateEditor::startDownload()
{
    if (isThreadRunning()) return;

    pendingUrl = linkBox.getText().trim();
    if (! (pendingUrl.startsWith ("http://") || pendingUrl.startsWith ("https://")))
    {
        statusLabel.setText ("Pega un link valido de YouTube", juce::dontSendNotification);
        return;
    }
    progress = 0.0;
    downloadBtn.setEnabled (false);
    startThread();
}

void Y2PrimateEditor::run()
{
    juce::File outDir (proc.outputFolder);
    outDir.createDirectory();

    auto ytdlp  = findTool ("yt-dlp");
    auto ffmpeg = findTool ("ffmpeg");

    juce::StringArray args;
    args.add (ytdlp.existsAsFile() ? ytdlp.getFullPathName() : "yt-dlp");
    args.addArray ({ "--newline", "--no-playlist", "-x", "--audio-format", "mp3", "--audio-quality", "0" });
    if (ffmpeg.existsAsFile())
        args.addArray ({ "--ffmpeg-location", ffmpeg.getParentDirectory().getFullPathName() });
    args.addArray ({ "-o", outDir.getChildFile ("%(title)s.%(ext)s").getFullPathName() });
    args.add (pendingUrl);

    setStatus ("Descargando...", 0.0f);

    juce::ChildProcess proc2;
    if (! proc2.start (args))
    {
        setStatus ("No encuentro yt-dlp. Ponlo en la carpeta 'tools' junto al plugin.", 0.0f);
        juce::MessageManager::callAsync ([this] { downloadBtn.setEnabled (true); });
        return;
    }

    juce::String line, lastError;
    char c;
    while (! threadShouldExit() && proc2.isRunning())
    {
        if (proc2.readProcessOutput (&c, 1) <= 0) { wait (20); continue; }
        if (c != '\n' && c != '\r') { line << c; continue; }

        if (line.contains ("[download]") && line.contains ("%"))
        {
            auto pct = line.fromFirstOccurrenceOf ("[download]", false, false).trim()
                           .upToFirstOccurrenceOf ("%", false, false).getFloatValue();
            setStatus ("Descargando... " + juce::String (pct, 1) + "%", pct / 100.0f);
        }
        else if (line.contains ("[ExtractAudio]"))
            setStatus ("Convirtiendo a MP3...", 1.0f);
        else if (line.startsWith ("ERROR"))
            lastError = line;

        line.clear();
    }
    if (threadShouldExit()) proc2.kill();

    const auto code = proc2.getExitCode();
    setStatus (code == 0 ? "Listo! MP3 guardado en tu carpeta"
                         : (lastError.isNotEmpty() ? lastError.substring (0, 90) : "Error al descargar"),
               code == 0 ? 1.0f : 0.0f);

    juce::MessageManager::callAsync ([this] { downloadBtn.setEnabled (true); });
}
