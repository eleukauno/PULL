#include "PluginProcessor.h"
#include "PluginEditor.h"

PullAudioProcessor::PullAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool PullAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

juce::AudioProcessorEditor* PullAudioProcessor::createEditor()
{
    return new PullAudioProcessorEditor (*this);
}

void PullAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("PULL");
    state.setProperty ("folder", downloader.getFolder().getFullPathName(), nullptr);
    state.setProperty ("format", format == Downloader::Format::wav ? "wav" : "mp3", nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PullAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        auto path = state.getProperty ("folder").toString();

        if (juce::File::isAbsolutePath (path))
            downloader.setFolder (juce::File (path));

        format = state.getProperty ("format").toString() == "wav" ? Downloader::Format::wav
                                                                  : Downloader::Format::mp3;
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PullAudioProcessor();
}
