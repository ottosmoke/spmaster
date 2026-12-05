#include "PluginEditor.h"
using namespace juce;
using namespace spui;

static constexpr int kW = 1000, kH = 640;

SPMasterEditor::SPMasterEditor (SPMasterProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    struct K { const char* id; const char* label; };
    static const K ks[] = { { "drive", "INPUT DRIVE" }, { "rate", "SAMPLE RATE" }, { "bits", "BIT DEPTH" }, { "comp", "COMPANDING" }, { "noise", "NOISE FLOOR" }, { "out", "OUTPUT" },
                            { "aa", "INPUT FILTER" }, { "slope", "FILTER SLOPE" }, { "outf", "OUTPUT FILTER" }, { "ssmhz", "SSM CUTOFF" }, { "ssmres", "SSM RESONANCE" }, { "mix", "DRY / WET" } };
    for (auto& k : ks) { knobs.push_back (std::make_unique<Knob> (proc.apvts, k.id, k.label)); addAndMakeVisible (*knobs.back()); }

    for (int i = 0; i < 7; ++i)
    {
        auto b = std::make_unique<TextButton> (kMachines[i].name);
        b->setRadioGroupId (101); b->setClickingTogglesState (false);
        b->onClick = [this, i] { proc.applyMachine (i); };
        addAndMakeVisible (*b); machineBtns.push_back (std::move (b));
    }
    struct T { const char* id; const char* label; };
    static const T ts[] = { { "bypass", "BYPASS" }, { "mono", "MONO" }, { "softclip", "SOFT CLIP" }, { "dither", "DITHER" }, { "ssm", "SSM FILTER" }, { "limiter", "LIMITER" } };
    for (auto& t : ts)
    {
        auto b = std::make_unique<TextButton> (t.label); b->setClickingTogglesState (true); addAndMakeVisible (*b);
        toggleAtt.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, t.id, *b)); toggles.push_back (std::move (b));
    }
    mIn = std::make_unique<Meter> (proc.inPeak, "IN"); mOut = std::make_unique<Meter> (proc.outPeak, "OUT");
    addAndMakeVisible (*mIn); addAndMakeVisible (*mOut);

    limits.setFixedAspectRatio ((double) kW / kH); limits.setMinimumSize (700, 448); limits.setMaximumSize (1800, 1152);
    setConstrainer (&limits); setResizable (true, true);
    setSize (kW, kH);
    startTimerHz (20);
}

void SPMasterEditor::timerCallback()
{
    const int m = jlimit (0, 6, (int) std::lround (proc.apvts.getRawParameterValue ("machine")->load()));
    for (int i = 0; i < 7; ++i) machineBtns[(size_t) i]->setToggleState (i == m, dontSendNotification);
    if (m != lastMachine) { lastMachine = m; repaint(); }
    repaint (getWidth() - getWidth() / 10, 0, getWidth() / 10, getHeight());   // meters
    for (auto& k : knobs) k->repaint();
}

void SPMasterEditor::paint (Graphics& g)
{
    const float u = (float) getWidth() / kW;
    g.fillAll (kBg);
    g.setColour (kPanel); g.fillRoundedRectangle (Rectangle<float> (12 * u, 12 * u, (kW - 24) * u, (kH - 24) * u), 10.f * u);
    g.setColour (kText); g.setFont (F (30.f * u, true)); g.drawText ("SP MASTER", Rectangle<int> ((int) (30 * u), (int) (20 * u), (int) (300 * u), (int) (40 * u)), Justification::centredLeft);
    g.setColour (kAccent); g.fillRect (Rectangle<float> (30 * u, 62 * u, 120 * u, 3 * u));
    g.setColour (kDim); g.setFont (F (13.f * u)); g.drawText ("early-90s sampler bus treatment", Rectangle<int> ((int) (190 * u), (int) (32 * u), (int) (360 * u), (int) (20 * u)), Justification::centredLeft);

    const auto& mi = kMachines[jlimit (0, 6, lastMachine < 0 ? 0 : lastMachine)];
    g.setColour (kLcdBg); g.fillRoundedRectangle (Rectangle<float> (30 * u, 124 * u, 940 * u, 34 * u), 4.f * u);
    g.setColour (kLcd); g.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 13.5f * u, Font::bold)));
    g.drawText (String (mi.title) + "  -  " + mi.blurb, Rectangle<int> ((int) (40 * u), (int) (124 * u), (int) (920 * u), (int) (34 * u)), Justification::centredLeft);

    g.setColour (kDim); g.setFont (F (11.5f * u, true));
    g.drawText ("CONVERTER", Rectangle<int> ((int) (30 * u), (int) (168 * u), (int) (200 * u), (int) (16 * u)), Justification::centredLeft);
    g.drawText ("FILTERS", Rectangle<int> ((int) (30 * u), (int) (368 * u), (int) (200 * u), (int) (16 * u)), Justification::centredLeft);
    g.setColour (kEdge); g.drawLine (110 * u, 176 * u, 800 * u, 176 * u); g.drawLine (90 * u, 376 * u, 800 * u, 376 * u);
    g.setColour (kDim); g.setFont (F (11.f * u));
    g.drawText ("orange dot on a knob = factory default (SP-1200)", Rectangle<int> ((int) (30 * u), (int) (600 * u), (int) (400 * u), (int) (18 * u)), Justification::centredLeft);
}

void SPMasterEditor::resized()
{
    const float u = (float) getWidth() / kW;
    auto R = [&] (float x, float y, float w, float h) { return Rectangle<int> ((int) (x * u), (int) (y * u), (int) (w * u), (int) (h * u)); };
    for (int i = 0; i < 7; ++i) machineBtns[(size_t) i]->setBounds (R (30 + i * 135.f, 76, 125, 38));
    // knobs: two rows of six
    for (int i = 0; i < 12; ++i)
    {
        const int row = i / 6, col = i % 6;
        knobs[(size_t) i]->setBounds (R (30 + col * 132.f, 186 + row * 196.f, 124, 178));
    }
    for (int i = 0; i < 6; ++i) toggles[(size_t) i]->setBounds (R (830, 186 + i * 52.f, 140, 44));
    mIn->setBounds (R (845, 505, 40, 100)); mOut->setBounds (R (915, 505, 40, 100));
}
