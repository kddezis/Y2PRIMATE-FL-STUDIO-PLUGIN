#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class Y2PrimateEditor : public juce::AudioProcessorEditor,
                        private juce::Thread
{
public:
    explicit Y2PrimateEditor (Y2PrimateProcessor&);
    ~Y2PrimateEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void run() override;                       // hilo de descarga + analisis
    void startDownload();
    void setStatus (const juce::String&, float progress = -1.0f);
    void updateShowBtnText();
    juce::File findTool (const juce::String& name) const;

    Y2PrimateProcessor& proc;

    juce::Image logo, banner, passport, vnzla;
    juce::TextEditor linkBox;
    juce::TextButton downloadBtn { "DESCARGAR MP3" };
    juce::TextButton pasteBtn    { "PEGAR" };
    juce::TextButton folderBtn   { "CARPETA" };
    juce::TextButton showBtn;
    juce::Label statusLabel, folderLabel;
    double progress = 0.0;
    juce::ProgressBar bar { progress };

    // resultados del analisis
    juce::String bpmText { "--" }, bpmAltText, keyText { "--" }, camelotText;
    juce::Rectangle<int> resultsArea;

    juce::String pendingUrl;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Y2PrimateEditor)
};
