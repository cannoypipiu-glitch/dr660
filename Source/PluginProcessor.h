#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>

class MemphisProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numPads = 16;
    static constexpr int firstNote = 36;   // C1 = pad 1
    static constexpr int maxVoices = 32;

    MemphisProcessor();
    ~MemphisProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Memphis Sampler"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void loadSample (int pad, const juce::File& file);
    juce::String getPadName (int pad) const;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Pad
    {
        juce::AudioBuffer<float> data;
        double sr = 44100.0;
        juce::String path, name;
    };

    struct Voice
    {
        bool active = false, releasing = false;
        int pad = 0;
        double pos = 0.0, speed = 1.0;
        float env = 0.f, decayCoef = 1.f, gainL = 1.f, gainR = 1.f;
    };

    void startVoice (int pad, float velocity);
    void releasePad (int pad);
    void renderVoices (juce::AudioBuffer<float>& buffer, int start, int num);
    void applyFx (juce::AudioBuffer<float>& buffer);

    std::array<Pad, numPads> pads;
    std::array<Voice, maxVoices> voices;
    int nextVoice = 0;
    juce::SpinLock padLock;

    double hostSr = 44100.0;
    float releaseCoef = 0.99f;

    // FX state
    float srrPhase = 0.f;
    float hold[2] { 0.f, 0.f };
    float lp[2] { 0.f, 0.f };

    std::array<std::atomic<float>*, numPads> pTune {}, pDecay {}, pLevel {}, pPan {}, pRev {}, pGate {}, pChoke {};
    std::atomic<float> *pBits = nullptr, *pRate = nullptr, *pDrive = nullptr, *pCut = nullptr, *pMaster = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MemphisProcessor)
};
