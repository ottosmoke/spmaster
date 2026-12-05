#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Engine.h"

struct MachineInfo { const char* name; const char* title; const char* blurb; };
extern const MachineInfo kMachines[7];

class SPMasterProcessor : public juce::AudioProcessor
{
public:
    SPMasterProcessor();
    ~SPMasterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { return l.getMainOutputChannelSet() == l.getMainInputChannelSet() && (l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono()); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SP Master"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // sets every knob to what the chosen machine had (machine 6 = Custom leaves everything alone)
    void applyMachine (int machine);

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inPeak { 0.f }, outPeak { 0.f };

private:
    spm::Settings readSettings() const;
    spm::Engine engine;
    double sr = 44100.0;
};
