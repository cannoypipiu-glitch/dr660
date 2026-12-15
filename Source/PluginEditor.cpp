#include "PluginEditor.h"

using namespace juce;

static const Colour kOrange (0xffff8a1f);
static const Colour kBg (0xff161616);

MemphisEditor::MemphisEditor (MemphisProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    laf.setColour (Slider::rotarySliderFillColourId, kOrange);
    laf.setColour (Slider::thumbColourId, Colours::white);
    laf.setColour (ToggleButton::tickColourId, kOrange);
    laf.setColour (ToggleButton::textColourId, Colours::white);
    setLookAndFeel (&laf);
    setSize (800, 560);

    for (int i = 0; i < MemphisProcessor::numPads; ++i)
    {
        addAndMakeVisible (padButtons[(size_t) i]);
        padButtons[(size_t) i].onStateChange = [this, i]
        {
            auto& b = padButtons[(size_t) i];
            const bool down = b.isDown();
            if (down && ! padDown[(size_t) i])
            {
                padDown[(size_t) i] = true;
                selectPad (i);
                proc.keyboardState.noteOn (1, MemphisProcessor::firstNote + i, 0.9f);
            }
            else if (! down && padDown[(size_t) i])
            {
                padDown[(size_t) i] = false;
                proc.keyboardState.noteOff (1, MemphisProcessor::firstNote + i, 0.f);
            }
        };
    }

    initKnob (kTune, "Tune", " st");
    initKnob (kDecay, "Decay", " ms");
    initKnob (kLevel, "Level");
    initKnob (kPan, "Pan");
    initKnob (kChoke, "Choke");
    initKnob (kBits, "Bits");
    initKnob (kRate, "Rate", " Hz");
    initKnob (kDrive, "Drive");
    initKnob (kCut, "Lowpass", " Hz");
    initKnob (kMaster, "Master");

    kBits.att   = std::make_unique<SliderAtt> (proc.apvts, "bits", kBits.slider);
    kRate.att   = std::make_unique<SliderAtt> (proc.apvts, "rate", kRate.slider);
    kDrive.att  = std::make_unique<SliderAtt> (proc.apvts, "drive", kDrive.slider);
    kCut.att    = std::make_unique<SliderAtt> (proc.apvts, "cutoff", kCut.slider);
    kMaster.att = std::make_unique<SliderAtt> (proc.apvts, "master", kMaster.slider);

    addAndMakeVisible (btnRev);
    addAndMakeVisible (btnGate);
    addAndMakeVisible (loadButton);
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Escolha um sample", File {}, "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        Component::SafePointer<MemphisEditor> safe (this);
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [safe] (const FileChooser& fc)
                              {
                                  if (safe == nullptr) return;
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile())
                                  {
                                      safe->proc.loadSample (safe->selected, f);
                                      safe->refreshPads();
                                  }
                              });
    };

    selectPad (0);
    refreshPads();
}

MemphisEditor::~MemphisEditor()
{
    setLookAndFeel (nullptr);
}

void MemphisEditor::initKnob (Knob& k, const String& name, const String& suffix)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16);
    k.slider.setTextValueSuffix (suffix);
    addAndMakeVisible (k.slider);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    addAndMakeVisible (k.label);
}

void MemphisEditor::placeKnob (Knob& k, Rectangle<int> r)
{
    k.label.setBounds (r.removeFromTop (16));
    k.slider.setBounds (r);
}

void MemphisEditor::rebuildPadAttachments()
{
    kTune.att.reset(); kDecay.att.reset(); kLevel.att.reset(); kPan.att.reset(); kChoke.att.reset();
    attRev.reset(); attGate.reset();

    const String s (selected);
    kTune.att  = std::make_unique<SliderAtt> (proc.apvts, "tune" + s, kTune.slider);
    kDecay.att = std::make_unique<SliderAtt> (proc.apvts, "decay" + s, kDecay.slider);
    kLevel.att = std::make_unique<SliderAtt> (proc.apvts, "level" + s, kLevel.slider);
    kPan.att   = std::make_unique<SliderAtt> (proc.apvts, "pan" + s, kPan.slider);
    kChoke.att = std::make_unique<SliderAtt> (proc.apvts, "choke" + s, kChoke.slider);
    attRev     = std::make_unique<ButtonAtt> (proc.apvts, "rev" + s, btnRev);
    attGate    = std::make_unique<ButtonAtt> (proc.apvts, "gate" + s, btnGate);
}

void MemphisEditor::selectPad (int i)
{
    selected = i;
    rebuildPadAttachments();
    refreshPads();
}

void MemphisEditor::refreshPads()
{
    for (int i = 0; i < MemphisProcessor::numPads; ++i)
    {
        auto& b = padButtons[(size_t) i];
        b.setButtonText (String (i + 1) + "\n" + proc.getPadName (i).substring (0, 12));
        b.setColour (TextButton::buttonColourId, i == selected ? kOrange.darker (0.2f) : Colour (0xff3a3a3a));
        b.setColour (TextButton::textColourOffId, Colours::white);
    }
    repaint();
}

void MemphisEditor::paint (Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kOrange);
    g.setFont (FontOptions (24.f, Font::bold));
    g.drawText ("MEMPHIS SAMPLER", 20, 8, 400, 32, Justification::centredLeft);
    g.setColour (Colours::grey);
    g.setFont (FontOptions (12.f));
    g.drawText ("16 pads  |  C1 = pad 1  |  arraste samples pra cima dos pads", 420, 8, 360, 32, Justification::centredRight);

    g.setColour (Colours::white);
    g.setFont (FontOptions (14.f, Font::bold));
    g.drawText ("PAD " + String (selected + 1) + " - " + proc.getPadName (selected), padHeader, Justification::centredLeft);
    g.drawText ("LO-FI / SAIDA", globalHeader, Justification::centredLeft);
}

void MemphisEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (36);

    auto left = area.removeFromLeft (400);
    for (int i = 0; i < MemphisProcessor::numPads; ++i)
    {
        const int row = 3 - i / 4, col = i % 4;
        padButtons[(size_t) i].setBounds (left.getX() + col * 100, left.getY() + row * 100, 96, 96);
    }

    auto right = area.withTrimmedLeft (20);
    padHeader = right.removeFromTop (22);

    auto r1 = right.removeFromTop (100);
    const int w = r1.getWidth() / 4;
    placeKnob (kTune,  r1.removeFromLeft (w));
    placeKnob (kDecay, r1.removeFromLeft (w));
    placeKnob (kLevel, r1.removeFromLeft (w));
    placeKnob (kPan,   r1);

    auto r2 = right.removeFromTop (100);
    placeKnob (kChoke, r2.removeFromLeft (w));
    btnRev.setBounds  (r2.removeFromLeft (w).withSizeKeepingCentre (w - 4, 28));
    btnGate.setBounds (r2.removeFromLeft (w).withSizeKeepingCentre (w - 4, 28));

    loadButton.setBounds (right.removeFromTop (34).reduced (0, 2));
    right.removeFromTop (10);
    globalHeader = right.removeFromTop (22);

    auto g1 = right.removeFromTop (100);
    placeKnob (kBits,  g1.removeFromLeft (w));
    placeKnob (kRate,  g1.removeFromLeft (w));
    placeKnob (kDrive, g1.removeFromLeft (w));
    placeKnob (kCut,   g1);

    auto g2 = right.removeFromTop (100);
    placeKnob (kMaster, g2.removeFromLeft (w));
}

bool MemphisEditor::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".aiff")
            || f.endsWithIgnoreCase (".flac") || f.endsWithIgnoreCase (".ogg"))
            return true;
    return false;
}

void MemphisEditor::filesDropped (const StringArray& files, int x, int y)
{
    int start = selected;
    for (int i = 0; i < MemphisProcessor::numPads; ++i)
        if (padButtons[(size_t) i].getBounds().contains (x, y)) { start = i; break; }

    int pad = start;
    for (auto& path : files)
    {
        if (pad >= MemphisProcessor::numPads) break;
        proc.loadSample (pad++, File (path));
    }
    selectPad (start);
}
