#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout MemphisProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < numPads; ++i)
    {
        const String s (i);
        const String n = "Pad " + String (i + 1) + " ";
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "tune" + s, 1 }, n + "Tune",
                        NormalisableRange<float> (-24.f, 24.f, 0.01f), 0.f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "decay" + s, 1 }, n + "Decay",
                        NormalisableRange<float> (10.f, 5000.f, 1.f, 0.4f), 5000.f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "level" + s, 1 }, n + "Level",
                        NormalisableRange<float> (0.f, 1.5f, 0.01f), 1.f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "pan" + s, 1 }, n + "Pan",
                        NormalisableRange<float> (-1.f, 1.f, 0.01f), 0.f));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "rev" + s, 1 }, n + "Reverse", false));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "gate" + s, 1 }, n + "Gate", false));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { "choke" + s, 1 }, n + "Choke", 0, 4, 0));
    }

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "bits", 1 }, "Bits",
                    NormalisableRange<float> (4.f, 16.f, 1.f), 12.f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "rate", 1 }, "Sample Rate",
                    NormalisableRange<float> (3000.f, 48000.f, 1.f, 0.4f), 48000.f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 }, "Drive",
                    NormalisableRange<float> (0.f, 1.f, 0.01f), 0.f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "cutoff", 1 }, "Lowpass",
                    NormalisableRange<float> (200.f, 20000.f, 1.f, 0.35f), 20000.f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master",
                    NormalisableRange<float> (0.f, 1.5f, 0.01f), 0.8f));
    return layout;
}

MemphisProcessor::MemphisProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int i = 0; i < numPads; ++i)
    {
        const String s (i);
        pTune[i]  = apvts.getRawParameterValue ("tune" + s);
        pDecay[i] = apvts.getRawParameterValue ("decay" + s);
        pLevel[i] = apvts.getRawParameterValue ("level" + s);
        pPan[i]   = apvts.getRawParameterValue ("pan" + s);
        pRev[i]   = apvts.getRawParameterValue ("rev" + s);
        pGate[i]  = apvts.getRawParameterValue ("gate" + s);
        pChoke[i] = apvts.getRawParameterValue ("choke" + s);
    }
    pBits   = apvts.getRawParameterValue ("bits");
    pRate   = apvts.getRawParameterValue ("rate");
    pDrive  = apvts.getRawParameterValue ("drive");
    pCut    = apvts.getRawParameterValue ("cutoff");
    pMaster = apvts.getRawParameterValue ("master");
}

bool MemphisProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void MemphisProcessor::prepareToPlay (double sr, int)
{
    hostSr = sr;
    releaseCoef = std::exp (-6.9f / (0.01f * (float) sr)); // ~10 ms
    for (auto& v : voices) v.active = false;
    srrPhase = 0.f;
    hold[0] = hold[1] = lp[0] = lp[1] = 0.f;
    keyboardState.reset();
}

String MemphisProcessor::getPadName (int pad) const
{
    return pads[(size_t) pad].name.isEmpty() ? String ("vazio") : pads[(size_t) pad].name;
}

void MemphisProcessor::loadSample (int pad, const File& file)
{
    if (pad < 0 || pad >= numPads) return;

    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 2) return;

    const int maxLen = (int) jmin<int64> (reader->lengthInSamples, (int64) (reader->sampleRate * 30.0));
    AudioBuffer<float> tmp (jmin (2, (int) reader->numChannels), maxLen);
    reader->read (&tmp, 0, maxLen, 0, true, true);

    {
        SpinLock::ScopedLockType sl (padLock);
        for (auto& v : voices)
            if (v.pad == pad) v.active = false;
        auto& p = pads[(size_t) pad];
        p.data = std::move (tmp);
        p.sr = reader->sampleRate;
        p.path = file.getFullPathName();
        p.name = file.getFileNameWithoutExtension();
    }
}

void MemphisProcessor::startVoice (int pad, float vel)
{
    auto& p = pads[(size_t) pad];
    if (p.data.getNumSamples() < 2) return;

    const int group = (int) pChoke[(size_t) pad]->load();
    if (group > 0)
        for (auto& v : voices)
            if (v.active && (int) pChoke[(size_t) v.pad]->load() == group)
                v.releasing = true;

    Voice* vp = nullptr;
    for (auto& v : voices)
        if (! v.active) { vp = &v; break; }
    if (vp == nullptr) { vp = &voices[(size_t) nextVoice]; nextVoice = (nextVoice + 1) % maxVoices; }

    const bool rev = pRev[(size_t) pad]->load() > 0.5f;
    const double ratio = std::pow (2.0, (double) pTune[(size_t) pad]->load() / 12.0) * p.sr / hostSr;
    const float decayMs = pDecay[(size_t) pad]->load();
    const float level = pLevel[(size_t) pad]->load() * vel;
    const float pan = pPan[(size_t) pad]->load();
    const float ang = (pan + 1.f) * 0.25f * MathConstants<float>::pi;

    vp->active = true;
    vp->releasing = false;
    vp->pad = pad;
    vp->speed = rev ? -ratio : ratio;
    vp->pos = rev ? (double) (p.data.getNumSamples() - 2) : 0.0;
    vp->env = 1.f;
    vp->decayCoef = decayMs >= 4990.f ? 1.f : std::exp (-6.9f / (decayMs * 0.001f * (float) hostSr));
    vp->gainL = std::cos (ang) * 1.4142f * level;
    vp->gainR = std::sin (ang) * 1.4142f * level;
}

void MemphisProcessor::releasePad (int pad)
{
    if (pGate[(size_t) pad]->load() < 0.5f) return;
    for (auto& v : voices)
        if (v.active && v.pad == pad) v.releasing = true;
}

void MemphisProcessor::renderVoices (AudioBuffer<float>& buffer, int start, int num)
{
    if (num <= 0) return;
    auto* outL = buffer.getWritePointer (0);
    auto* outR = buffer.getWritePointer (1);

    for (auto& v : voices)
    {
        if (! v.active) continue;
        auto& p = pads[(size_t) v.pad];
        const int len = p.data.getNumSamples();
        const int chans = p.data.getNumChannels();
        if (len < 2 || chans < 1) { v.active = false; continue; }
        const float* l = p.data.getReadPointer (0);
        const float* r = p.data.getReadPointer (chans > 1 ? 1 : 0);

        for (int s = start; s < start + num; ++s)
        {
            if (v.pos < 0.0 || v.pos >= (double) (len - 1)) { v.active = false; break; }
            const int i = (int) v.pos;
            const float fr = (float) (v.pos - (double) i);
            const float sl = l[i] + (l[i + 1] - l[i]) * fr;
            const float sr = r[i] + (r[i + 1] - r[i]) * fr;
            outL[s] += sl * v.env * v.gainL;
            outR[s] += sr * v.env * v.gainR;
            v.pos += v.speed;
            v.env *= v.releasing ? releaseCoef : v.decayCoef;
            if (v.env < 0.0005f) { v.active = false; break; }
        }
    }
}

void MemphisProcessor::applyFx (AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const float bits = pBits->load();
    const float levels = std::pow (2.f, bits - 1.f);
    const bool doBits = bits < 15.5f;
    const float rate = pRate->load();
    const bool doSrr = rate < (float) hostSr * 0.99f;
    const float step = rate / (float) hostSr;
    const float drive = 1.f + pDrive->load() * 9.f;
    const bool doDrive = pDrive->load() > 0.001f;
    const float fc = pCut->load();
    const bool doLp = fc < 19000.f;
    const float a = 1.f - std::exp (-MathConstants<float>::twoPi * fc / (float) hostSr);
    const float master = pMaster->load();

    float* ch[2] { buffer.getWritePointer (0), buffer.getWritePointer (1) };

    for (int s = 0; s < n; ++s)
    {
        bool update = false;
        if (doSrr) { srrPhase += step; if (srrPhase >= 1.f) { srrPhase -= 1.f; update = true; } }

        for (int c = 0; c < 2; ++c)
        {
            float x = ch[c][s];
            if (doSrr) { if (update) hold[c] = x; x = hold[c]; }
            if (doBits)
            {
                x = jlimit (-1.f, 1.f, x);
                x = std::round (x * levels) / levels;
            }
            if (doDrive) x = std::tanh (x * drive);
            if (doLp) { lp[c] += a * (x - lp[c]); x = lp[c]; }
            ch[c][s] = x * master;
        }
    }
}

void MemphisProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    buffer.clear();
    const int n = buffer.getNumSamples();

    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    SpinLock::ScopedTryLockType lock (padLock);
    if (! lock.isLocked()) return;

    int pos = 0;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int t = jlimit (pos, n, meta.samplePosition);
        renderVoices (buffer, pos, t - pos);
        pos = t;

        if (msg.isNoteOn())
        {
            const int pad = msg.getNoteNumber() - firstNote;
            if (pad >= 0 && pad < numPads) startVoice (pad, msg.getFloatVelocity());
        }
        else if (msg.isNoteOff())
        {
            const int pad = msg.getNoteNumber() - firstNote;
            if (pad >= 0 && pad < numPads) releasePad (pad);
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            for (auto& v : voices) v.releasing = true;
        }
    }
    renderVoices (buffer, pos, n - pos);
    applyFx (buffer);
}

void MemphisProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    for (int i = 0; i < numPads; ++i)
        state.setProperty ("path" + String (i), pads[(size_t) i].path, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void MemphisProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            for (int i = 0; i < numPads; ++i)
            {
                const File f (vt.getProperty ("path" + String (i)).toString());
                if (f.existsAsFile()) loadSample (i, f);
            }
        }
    }
}

AudioProcessorEditor* MemphisProcessor::createEditor() { return new MemphisEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MemphisProcessor(); }
