#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

struct AnalysisResult
{
    bool ok = false;
    double bpm = 0.0;
    juce::String key;      // ej: "F# minor"
    juce::String camelot;  // ej: "11A"
};

// Decodifica el audio y estima BPM + tonalidad. Pensado para correr en un hilo de fondo.
AnalysisResult analyseTrack (const juce::File& file);
