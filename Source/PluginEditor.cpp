#include "PluginEditor.h"
#include "BinaryData.h"
#include "Analyzer.h"

static const juce::Colour kGreen  (0xff39ff14);
static const juce::Colour kRed    (0xffe53935);
static const juce::Colour kDark   (0xff0b0f0b);

static constexpr int kWidth   = 600;
static constexpr int kHeroH   = 276;   // alto de la imagen grande
static constexpr int kHeaderH = 84;    // fila de logo + titulo
static constexpr int kTopOfUI = kHeroH + kHeaderH;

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

    for (auto* b : { &downloadBtn, &pasteBtn, &folderBtn, &showBtn })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::black.withAlpha (0.8f));
        b->setColour (juce::TextButton::textColourOffId, kGreen);
        addAndMakeVisible (b);
    }
    downloadBtn.setColour (juce::TextButton::buttonColourId, kRed);
    downloadBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    // Boton ON/OFF: mostrar en carpeta al terminar
    showBtn.setClickingTogglesState (true);
    showBtn.setToggleState (proc.openFolderWhenDone, juce::dontSendNotification);
    showBtn.setColour (juce::TextButton::buttonOnColourId, kGreen);
    showBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    showBtn.onClick = [this]
    {
        proc.openFolderWhenDone = showBtn.getToggleState();
        updateShowBtnText();
    };
    updateShowBtnText();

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

    setSize (kWidth, 650);
}

Y2PrimateEditor::~Y2PrimateEditor()
{
    stopThread (3000);
}

void Y2PrimateEditor::updateShowBtnText()
{
    showBtn.setButtonText (showBtn.getToggleState() ? "MOSTRAR EN CARPETA: ON" : "MOSTRAR EN CARPETA: OFF");
}

void Y2PrimateEditor::paint (juce::Graphics& g)
{
    // fondo oscuro con un toque verde
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0f2a0f), 0.0f, (float) kHeroH,
                                             kDark, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // IMAGEN GRANDE ("Vamos a trabajar MANO"), sin oscurecer, mostrando el 82% de arriba
    if (banner.isValid())
    {
        const int srcH = (int) ((float) banner.getHeight() * 0.82f);
        g.drawImage (banner, 0, 0, kWidth, kHeroH, 0, 0, banner.getWidth(), srcH);
    }
    g.setColour (kGreen);
    g.fillRect (0, kHeroH, kWidth, 2);

    // Logo + titulo
    if (logo.isValid())
        g.drawImage (logo, juce::Rectangle<float> (14.0f, (float) kHeroH + 8.0f, 68.0f, 68.0f),
                     juce::RectanglePlacement::centred);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("Y2PRIMATE V2", 94, kHeroH + 8, 300, 36, juce::Justification::left);
    g.setColour (kGreen);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText ("LA SECUELA", 96, kHeroH + 42, 300, 22, juce::Justification::left);
    g.setColour (juce::Colours::lightgrey);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("by kddezis", 97, kHeroH + 62, 200, 16, juce::Justification::left);

    // Badges a la derecha: VNZLA + pasaporte
    const int by = kHeroH + 12;
    if (passport.isValid())
        g.drawImage (passport, juce::Rectangle<float> ((float) kWidth - 14.0f - 46.0f, (float) by, 46.0f, 62.0f),
                     juce::RectanglePlacement::centred);
    if (vnzla.isValid())
        g.drawImage (vnzla, juce::Rectangle<float> ((float) kWidth - 14.0f - 46.0f - 10.0f - 62.0f, (float) by, 62.0f, 62.0f),
                     juce::RectanglePlacement::centred);

    // Panel de resultados: BPM + KEY
    if (! resultsArea.isEmpty())
    {
        auto area = resultsArea;
        auto left = area.removeFromLeft (area.getWidth() / 2 - 5);
        area.removeFromLeft (10);
        auto right = area;

        auto panel = [&] (juce::Rectangle<int> r, const juce::String& title, const juce::String& value,
                          const juce::String& sub, float valueSize)
        {
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.fillRoundedRectangle (r.toFloat(), 10.0f);
            g.setColour (kGreen);
            g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.5f);

            g.setColour (juce::Colours::grey);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (title, r.getX() + 12, r.getY() + 6, r.getWidth() - 24, 16, juce::Justification::left);

            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (valueSize, juce::Font::bold));
            g.drawText (value, r.getX() + 12, r.getY() + 20, r.getWidth() - 24, 34, juce::Justification::centred);

            if (sub.isNotEmpty())
            {
                g.setColour (kGreen);
                g.setFont (juce::FontOptions (13.0f));
                g.drawText (sub, r.getX() + 12, r.getBottom() - 20, r.getWidth() - 24, 16, juce::Justification::centred);
            }
        };

        panel (left,  "BPM", bpmText, bpmAltText, 32.0f);
        panel (right, "KEY", keyText, camelotText.isNotEmpty() ? "Camelot " + camelotText : juce::String(), 26.0f);
    }
}

void Y2PrimateEditor::resized()
{
    auto r = getLocalBounds().withTrimmedTop (kTopOfUI).reduced (20, 4);

    auto row = r.removeFromTop (38);
    pasteBtn.setBounds (row.removeFromRight (80));
    row.removeFromRight (8);
    linkBox.setBounds (row);

    r.removeFromTop (10);
    downloadBtn.setBounds (r.removeFromTop (46));

    r.removeFromTop (10);
    bar.setBounds (r.removeFromTop (20));

    r.removeFromTop (4);
    statusLabel.setBounds (r.removeFromTop (24));

    r.removeFromTop (6);
    resultsArea = r.removeFromTop (74);

    r.removeFromTop (12);
    auto fr = r.removeFromTop (28);
    folderBtn.setBounds (fr.removeFromLeft (80));
    fr.removeFromLeft (8);
    showBtn.setBounds (fr.removeFromLeft (190));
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
    bpmText = "--"; bpmAltText = {}; keyText = "--"; camelotText = {};
    repaint();
    downloadBtn.setEnabled (false);
    startThread();
}

void Y2PrimateEditor::run()
{
    juce::File outDir (proc.outputFolder);
    outDir.createDirectory();
    const auto startTime = juce::Time::getCurrentTime();

    auto ytdlp  = findTool ("yt-dlp");
    auto ffmpeg = findTool ("ffmpeg");

    juce::StringArray args;
    args.add (ytdlp.existsAsFile() ? ytdlp.getFullPathName() : "yt-dlp");
    args.addArray ({ "--newline", "--no-playlist", "--encoding", "utf-8",
                     "-x", "--audio-format", "mp3", "--audio-quality", "0" });
    if (ffmpeg.existsAsFile())
        args.addArray ({ "--ffmpeg-location", ffmpeg.getParentDirectory().getFullPathName() });
    args.addArray ({ "-o", outDir.getChildFile ("%(title)s.%(ext)s").getFullPathName() });
    args.add (pendingUrl);

    setStatus ("Descargando...", 0.0f);

    juce::ChildProcess proc2;
    if (! proc2.start (args))
    {
        setStatus ("No encuentro yt-dlp. Ponlo en la carpeta 'tools' junto al plugin.", 0.0f);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Y2PrimateEditor> (this)]
                                         { if (safe != nullptr) safe->downloadBtn.setEnabled (true); });
        return;
    }

    juce::String lastError, destPath;

    auto handleLine = [&] (const juce::String& line)
    {
        if (line.contains ("[download]") && line.contains ("%") && ! line.contains ("Destination"))
        {
            auto pct = line.fromFirstOccurrenceOf ("[download]", false, false).trim()
                           .upToFirstOccurrenceOf ("%", false, false).getFloatValue();
            setStatus ("Descargando... " + juce::String (pct, 1) + "%", pct / 100.0f);
        }
        else if (line.startsWith ("[ExtractAudio]"))
        {
            setStatus ("Convirtiendo a MP3...", 1.0f);
            if (line.contains ("Destination:"))
                destPath = line.fromFirstOccurrenceOf ("Destination:", false, false).trim();
            else if (line.contains ("Not converting audio "))
                destPath = line.fromFirstOccurrenceOf ("Not converting audio ", false, false)
                               .upToLastOccurrenceOf ("; file is already", false, false).trim();
        }
        else if (line.startsWith ("ERROR"))
            lastError = line;
    };

    std::string raw;
    char c;
    while (! threadShouldExit())
    {
        if (proc2.readProcessOutput (&c, 1) <= 0)
        {
            if (! proc2.isRunning()) break;
            wait (20);
            continue;
        }
        if (c != '\n' && c != '\r') { raw.push_back (c); continue; }
        if (! raw.empty()) { handleLine (juce::String::fromUTF8 (raw.c_str())); raw.clear(); }
    }
    if (! raw.empty()) handleLine (juce::String::fromUTF8 (raw.c_str()));

    if (threadShouldExit()) { proc2.kill(); return; }

    proc2.waitForProcessToFinish (10000);
    const bool ok = proc2.getExitCode() == 0;

    auto reEnable = [safe = juce::Component::SafePointer<Y2PrimateEditor> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->downloadBtn.setEnabled (true); });
    };

    if (! ok)
    {
        setStatus (lastError.isNotEmpty() ? lastError.substring (0, 90) : "Error al descargar", 0.0f);
        reEnable();
        return;
    }

    // Localizar el MP3 final
    juce::File file (destPath);
    if (! file.existsAsFile())
    {
        juce::Time newest;
        for (auto& f : outDir.findChildFiles (juce::File::findFiles, false, "*.mp3"))
        {
            auto t = f.getLastModificationTime();
            if (t >= startTime - juce::RelativeTime::seconds (10) && t > newest) { newest = t; file = f; }
        }
    }

    AnalysisResult res;
    if (file.existsAsFile())
    {
        setStatus ("Analizando BPM y key...", 1.0f);
        res = analyseTrack (file);
    }

    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Y2PrimateEditor> (this), file, res]
    {
        if (safe == nullptr) return;

        if (res.ok)
        {
            const double r = std::round (res.bpm);
            safe->bpmText     = std::abs (res.bpm - r) < 0.3 ? juce::String ((int) r) : juce::String (res.bpm, 1);
            safe->bpmAltText  = res.bpm >= 110.0 ? "half-time: " + juce::String ((int) std::lround (res.bpm / 2.0))
                                                 : "double-time: " + juce::String ((int) std::lround (res.bpm * 2.0));
            safe->keyText     = res.key;
            safe->camelotText = res.camelot;
        }
        else
        {
            safe->bpmText = "--"; safe->bpmAltText = {}; safe->keyText = "--"; safe->camelotText = {};
        }

        safe->statusLabel.setText (file.existsAsFile() ? "Listo! " + file.getFileNameWithoutExtension()
                                                       : "Listo! MP3 guardado en tu carpeta",
                                   juce::dontSendNotification);
        safe->progress = 1.0;
        safe->downloadBtn.setEnabled (true);
        safe->repaint();

        if (safe->proc.openFolderWhenDone)
        {
            if (file.existsAsFile()) file.revealToUser();
            else juce::File (safe->proc.outputFolder).startAsProcess();
        }
    });
}
