#include "PluginProcessor.h"
#include "PluginEditor.h"

Y2PrimateProcessor::Y2PrimateProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    outputFolder = juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                       .getChildFile ("Y2PRIMATE").getFullPathName();
}

juce::AudioProcessorEditor* Y2PrimateProcessor::createEditor()
{
    return new Y2PrimateEditor (*this);
}

void Y2PrimateProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::MemoryOutputStream s (dest, true);
    s.writeString (outputFolder);
    s.writeBool (openFolderWhenDone);
}

void Y2PrimateProcessor::setStateInformation (const void* data, int size)
{
    juce::MemoryInputStream s (data, (size_t) size, false);
    auto f = s.readString();
    if (f.isNotEmpty()) outputFolder = f;
    if (! s.isExhausted()) openFolderWhenDone = s.readBool();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Y2PrimateProcessor();
}
