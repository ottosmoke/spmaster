#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;
using spm::Tables;

// What each machine is, as far as the published documentation goes ("~" = estimated, see TUTORIAL.md)
const MachineInfo kMachines[7] = {
    { "SP-1200", "E-mu SP-1200 (1987)",   "12-bit linear, 26.04 kHz, drop-sample, no reconstruction filter. ~10 kHz input filter." },
    { "SP-12",   "E-mu SP-12 (1985)",     "Same design as the SP-1200 but sampling at 27.5 kHz." },
    { "MPC60",   "Akai/Linn MPC60 (1988)", "40 kHz, 16-bit converters, samples stored 12-bit non-linear, about 18 kHz bandwidth." },
    { "MPC3000", "Akai MPC3000 (1994)",   "16-bit linear, 44.1 kHz: the clean one. Mostly just a gentle band limit." },
    { "S950",    "Akai S950 (1988)",      "12-bit linear, 7.5-48 kHz variable, bandwidth = rate / 2.5 with a steep (6th-order) filter." },
    { "S900",    "Akai S900 (1986)",      "12-bit linear, 7.5-40 kHz variable. Same family as the S950, 16 kHz top bandwidth." },
    { "Custom",  "Custom",                "Your own mix of everything." } };

template <size_t N> static int idxOf (const double (&a)[N], double v) { int best = 0; for (size_t i = 0; i < N; ++i) if (std::abs (a[i] - v) < std::abs (a[best] - v)) best = (int) i; return best; }
template <size_t N> static int idxOf (const int (&a)[N], int v) { for (size_t i = 0; i < N; ++i) if (a[i] == v) return (int) i; return 0; }

static String khz (double v)
{
    if (v < 1000.0) return String ((int) v) + " Hz";
    const double k = v / 1000.0; String t (k, 3);                      // 26.040 -> 26.04, 40.000 -> 40
    if (t.contains (".")) { while (t.endsWithChar ('0')) t = t.dropLastCharacters (1); if (t.endsWithChar ('.')) t = t.dropLastCharacters (1); }
    return t + " kHz";
}

static AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto B  = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto Ch = [&] (const char* id, const char* name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    StringArray machine; for (auto& m : kMachines) machine.add (m.name);
    StringArray rate, bits, aa, slope, comp { "Off", "Mild", "MPC60", "Strong", "Extreme" }, outf, noise, drive, level, ssmHz, ssmRes, mix;
    for (auto v : Tables::rate) rate.add (khz (v));
    for (auto v : Tables::bits) bits.add (String (v) + "-bit");
    for (auto v : Tables::aa) aa.add (v == 0 ? "Off" : v < 0 ? "Auto" : khz (v));
    slope = { "12 dB/oct", "24 dB/oct", "36 dB/oct" };
    for (auto v : Tables::outHz) outf.add (v == 0 ? "Off" : khz (v));
    for (auto v : Tables::noiseDb) noise.add (v < -150 ? "Off" : String ((int) v) + " dB");
    for (auto v : Tables::driveDb) drive.add ((v > 0 ? "+" : "") + String ((int) v) + " dB");
    for (auto v : Tables::levelDb) level.add ((v > 0 ? "+" : "") + String ((int) v) + " dB");
    for (auto v : Tables::ssmHz) ssmHz.add (khz (v));
    for (auto v : Tables::ssmRes) ssmRes.add (String ((int) std::lround (v * 100)) + " %");
    for (int i = 0; i < Tables::nMix; ++i) mix.add (String (i * 10) + " %");

    Ch ("machine", "Machine", machine, 0);
    Ch ("drive", "Input drive", drive, 4);
    Ch ("rate", "Sample rate", rate, idxOf (Tables::rate, 26040));
    Ch ("bits", "Bit depth", bits, idxOf (Tables::bits, 12));
    Ch ("comp", "Companding", comp, 0);
    Ch ("noise", "Noise floor", noise, idxOf (Tables::noiseDb, -72));
    Ch ("aa", "Input filter", aa, idxOf (Tables::aa, 10000));
    Ch ("slope", "Input filter slope", slope, 1);
    Ch ("outf", "Output filter", outf, 0);
    Ch ("ssmhz", "SSM cutoff", ssmHz, Tables::nSsmHz - 1);
    Ch ("ssmres", "SSM resonance", ssmRes, 0);
    Ch ("out", "Output level", level, 4);
    Ch ("mix", "Dry / wet", mix, 10);
    B  ("ssm", "SSM filter on", false);
    B  ("mono", "Mono", false);
    B  ("softclip", "Soft converter clip", true);
    B  ("dither", "Dither", false);
    B  ("limiter", "Output limiter", true);
    B  ("bypass", "Bypass", false);
    return { p.begin(), p.end() };
}

SPMasterProcessor::SPMasterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SPMASTER", makeLayout())
{}

static float raw (const AudioProcessorValueTreeState& a, const char* id) { return a.getRawParameterValue (id)->load(); }

spm::Settings SPMasterProcessor::readSettings() const
{
    spm::Settings s;
    auto at = [&] (const char* id, int n) { return jlimit (0, n - 1, (int) std::lround (raw (apvts, id))); };
    s.driveDb  = Tables::driveDb[at ("drive", Tables::nDrive)];
    s.rateHz   = Tables::rate[at ("rate", Tables::nRate)];
    s.bits     = Tables::bits[at ("bits", Tables::nBits)];
    s.mu       = Tables::mu[at ("comp", Tables::nComp)];
    s.noiseDb  = Tables::noiseDb[at ("noise", Tables::nNoise)];
    s.aaHz     = Tables::aa[at ("aa", Tables::nAA)];
    s.aaOrder  = Tables::slopeOrder[at ("slope", Tables::nSlope)];
    s.outHz    = Tables::outHz[at ("outf", Tables::nOut)];
    s.ssmHz    = Tables::ssmHz[at ("ssmhz", Tables::nSsmHz)];
    s.ssmRes   = Tables::ssmRes[at ("ssmres", Tables::nSsmRes)];
    s.outDb    = Tables::levelDb[at ("out", Tables::nLevel)];
    s.mix      = at ("mix", Tables::nMix) / 10.0;
    s.ssmOn    = raw (apvts, "ssm") > 0.5f;
    s.mono     = raw (apvts, "mono") > 0.5f;
    s.softClip = raw (apvts, "softclip") > 0.5f;
    s.dither   = raw (apvts, "dither") > 0.5f;
    s.limiter  = raw (apvts, "limiter") > 0.5f;
    s.bypass   = raw (apvts, "bypass") > 0.5f;
    return s;
}

void SPMasterProcessor::prepareToPlay (double sampleRate, int) { sr = sampleRate; engine.prepare (sr); }

void SPMasterProcessor::processBlock (AudioBuffer<float>& buf, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const int nc = jmin (2, buf.getNumChannels()), n = buf.getNumSamples();
    for (int c = nc; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (nc == 0) return;

    float pk = 0.f; for (int c = 0; c < nc; ++c) pk = jmax (pk, buf.getMagnitude (c, 0, n));
    inPeak.store (jmax (pk, inPeak.load() * 0.9f));

    engine.set (readSettings());
    engine.process (buf.getArrayOfWritePointers(), nc, n);

    pk = 0.f; for (int c = 0; c < nc; ++c) pk = jmax (pk, buf.getMagnitude (c, 0, n));
    outPeak.store (jmax (pk, outPeak.load() * 0.9f));
}

void SPMasterProcessor::applyMachine (int m)
{
    auto set = [&] (const char* id, int idx) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 ((float) idx)); };
    set ("machine", m);
    if (m < 0 || m >= 6) return;
    struct P { double rate; int bits; double aa; int slope; double mu, outHz, noise; };
    static const P pr[6] = {
        { 26040, 12, 10000, 4, 0,  0,     -72 },    // SP-1200
        { 27500, 12, 10000, 4, 0,  0,     -72 },    // SP-12
        { 40000, 12, 18000, 4, 10, 18000, -78 },    // MPC60
        { 44100, 16, 20000, 4, 0,  0,     -84 },    // MPC3000
        { 32000, 12, -1,    6, 0,  0,     -78 },    // S950
        { 32000, 12, -1,    6, 0,  0,     -72 } };  // S900
    const P& p = pr[m];
    set ("rate", idxOf (Tables::rate, p.rate));     set ("bits", idxOf (Tables::bits, p.bits));
    set ("aa", idxOf (Tables::aa, p.aa));           set ("slope", idxOf (Tables::slopeOrder, p.slope));
    set ("comp", idxOf (Tables::mu, p.mu));         set ("outf", idxOf (Tables::outHz, p.outHz));
    set ("noise", idxOf (Tables::noiseDb, p.noise));
    set ("drive", 4); set ("out", 4); set ("ssmres", 0); set ("ssmhz", Tables::nSsmHz - 1);
    for (const char* id : { "ssm", "mono", "dither" }) if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (0.f);
    for (const char* id : { "softclip", "limiter" }) if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (1.f);
}

void SPMasterProcessor::getStateInformation (MemoryBlock& dest)
{ if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest); }

void SPMasterProcessor::setStateInformation (const void* data, int size)
{ if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (ValueTree::fromXml (*xml)); }

AudioProcessorEditor* SPMasterProcessor::createEditor() { return new SPMasterEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SPMasterProcessor(); }
