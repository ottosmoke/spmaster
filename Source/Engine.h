// Sampler-bus engine: pure C++17, no JUCE dependency, so it can be unit-tested on its own.
//
// Signal path (one block per stage of the real machines):
//   input trim -> anti-alias (input) filter -> converter clip -> sample at the machine's rate (drop-sample)
//   -> quantiser (linear, or companded like the MPC60) -> zero-order hold (no reconstruction filter) -> DAC noise
//   -> optional output filter -> optional SSM2044-style resonant ladder -> output trim -> safety limiter -> dry/wet
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace spm
{
constexpr double kPi = 3.14159265358979323846;

// ---- the notch tables: every stepped knob walks through one of these ------------------------------------
struct Tables
{
    static constexpr int nRate = 16;   static constexpr double rate[nRate] = { 7500, 10000, 12000, 15000, 16000, 20000, 22050, 24000, 26040, 27500, 30000, 32000, 36000, 40000, 44100, 48000 };
    static constexpr int nBits = 7;    static constexpr int bits[nBits] = { 4, 6, 8, 10, 12, 14, 16 };
    static constexpr int nAA = 15;     static constexpr double aa[nAA] = { 0, -1, 3000, 4000, 5000, 6000, 8000, 10000, 12000, 14000, 16000, 17000, 18000, 19200, 20000 };   // 0 = off, -1 = auto (rate / 2.5)
    static constexpr int nSlope = 3;   static constexpr int slopeOrder[nSlope] = { 2, 4, 6 };                                        // 12 / 24 / 36 dB per octave
    static constexpr int nComp = 5;    static constexpr double mu[nComp] = { 0, 4, 10, 30, 100 };
    static constexpr int nOut = 9;     static constexpr double outHz[nOut] = { 0, 18000, 16000, 12000, 10000, 8000, 6000, 4000, 3000 };
    static constexpr int nNoise = 7;   static constexpr double noiseDb[nNoise] = { -200, -84, -78, -72, -66, -60, -54 };
    static constexpr int nDrive = 9;   static constexpr double driveDb[nDrive] = { -12, -9, -6, -3, 0, 3, 6, 9, 12 };
    static constexpr int nLevel = 7;   static constexpr double levelDb[nLevel] = { -12, -9, -6, -3, 0, 3, 6 };
    static constexpr int nSsmHz = 11;  static constexpr double ssmHz[nSsmHz] = { 200, 300, 500, 800, 1200, 2000, 3000, 5000, 8000, 12000, 16000 };
    static constexpr int nSsmRes = 5;  static constexpr double ssmRes[nSsmRes] = { 0, 0.25, 0.5, 0.75, 0.9 };
    static constexpr int nMix = 11;    // 0, 10 ... 100 %
};

struct Settings
{
    double driveDb = 0, rateHz = 26040, aaHz = 10000;   // aaHz: 0 off, <0 auto
    int bits = 12, aaOrder = 4, outOrder = 4;
    double mu = 0, outHz = 0, noiseDb = -72;
    bool ssmOn = false; double ssmHz = 16000, ssmRes = 0;
    double outDb = 0, mix = 1.0;
    bool mono = false, softClip = true, dither = false, limiter = true, bypass = false;
};

class Engine
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); dirty = true; gDrive = gOut = 1.0; gMix = 1.0; }
    void reset()
    {
        for (auto& c : ch) c = Chan();
        acc = 0.0; rng = 22222u;
    }
    void set (const Settings& s) { st = s; dirty = true; }

    // in-place, 1 or 2 channels
    void process (float* const* io, int numCh, int n)
    {
        if (dirty) updateCoefs();
        const int nc = std::min (2, numCh);
        const double r = st.rateHz / fs;
        const double tDrive = std::pow (10.0, st.driveDb / 20.0), tOut = std::pow (10.0, st.outDb / 20.0), tMix = st.bypass ? 0.0 : st.mix;
        const double noisePk = st.noiseDb <= -150.0 ? 0.0 : std::pow (10.0, st.noiseDb / 20.0) * 1.7320508;   // uniform noise, rms = value
        const double L = std::pow (2.0, st.bits - 1), lmax = (L - 1.0) / L;
        const double lnMu = st.mu > 0.0 ? std::log1p (st.mu) : 1.0;
        for (int i = 0; i < n; ++i)
        {
            gDrive += (tDrive - gDrive) * 0.004; gOut += (tOut - gOut) * 0.004; gMix += (tMix - gMix) * 0.004;
            float dry[2] = { 0.f, 0.f };
            for (int c = 0; c < nc; ++c) dry[c] = io[c][i];
            double x[2] = { dry[0], nc > 1 ? (double) dry[1] : (double) dry[0] };
            if (st.mono && nc > 1) { const double m = 0.5 * (x[0] + x[1]); x[0] = x[1] = m; }

            // input trim, anti-alias filter, converter clip
            double f[2];
            for (int c = 0; c < nc; ++c)
            {
                double v = x[c] * gDrive;
                for (int k = 0; k < nAA; ++k) v = ch[c].aa[k].run (v);
                f[c] = st.softClip ? softClip (v, 0.8, 1.0) : std::max (-1.0, std::min (lmax, v));
                if (st.softClip) f[c] = std::max (-1.0, std::min (lmax, f[c]));
            }

            // sample at the machine's rate: the capture instant is located between two host samples
            for (int c = 0; c < nc; ++c) { auto& h = ch[c].h; h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = f[c]; }
            acc += r;
            while (acc >= 1.0)
            {
                acc -= 1.0;
                const double u = 1.0 - std::min (1.0, acc / r);          // capture instant, between the two middle history samples (one host sample late)
                for (int c = 0; c < nc; ++c)
                {
                    const auto& h = ch[c].h;                            // cubic (Catmull-Rom) read of the continuous signal at the capture instant
                    const double v = h[1] + 0.5 * u * (h[2] - h[0] + u * (2.0 * h[0] - 5.0 * h[1] + 4.0 * h[2] - h[3] + u * (3.0 * (h[1] - h[2]) + h[3] - h[0])));
                    ch[c].held = quantise (std::max (-1.0, std::min (lmax, v)), L, lmax, lnMu);
                }
            }

            // DAC side
            for (int c = 0; c < nc; ++c)
            {
                double y = ch[c].held;
                if (noisePk > 0.0) y += noisePk * rnd();
                for (int k = 0; k < nOut; ++k) y = ch[c].out[k].run (y);
                if (st.ssmOn) y = ch[c].ladder.run (y, gLad, kRes, kComp);
                y *= gOut;
                if (st.limiter) y = softClip (y, 0.85, 1.0);
                const double w = gMix;
                io[c][i] = (float) (dry[c] * (1.0 - w) + y * w);
            }
            if (nc == 1) {}
        }
    }

private:
    struct Bq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; bool on = false;
        double run (double x) { if (! on) return x; const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void lp (double fc, double Q, double fsr)
        {
            const double w = 2.0 * kPi * fc / fsr, c = std::cos (w), al = std::sin (w) / (2.0 * Q), a0 = 1.0 + al;
            b0 = (1.0 - c) / 2.0 / a0; b1 = (1.0 - c) / a0; b2 = b0; a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0; on = true;
        }
    };
    struct Ladder   // four saturating one-pole stages with feedback: the shape of the SSM2044 / SSI2144 family
    {
        double s[4] = { 0, 0, 0, 0 };
        static double sat (double x) { return 1.5 * std::tanh (x / 1.5); }
        double run (double in, double g, double k, double comp)
        {
            for (int sub = 0; sub < 2; ++sub)
            {
                const double u = sat (in - k * s[3]);
                s[0] += g * (u - sat (s[0])); s[1] += g * (sat (s[0]) - sat (s[1]));
                s[2] += g * (sat (s[1]) - sat (s[2])); s[3] += g * (sat (s[2]) - sat (s[3]));
            }
            return s[3] * comp;
        }
    };
    struct Chan { Bq aa[3], out[2]; Ladder ladder; double h[4] = { 0, 0, 0, 0 }, held = 0; };
    static constexpr int nAA = 3, nOut = 2;

    static double softClip (double x, double knee, double ceil)
    {
        const double a = std::abs (x); if (a <= knee) return x;
        const double r = ceil - knee; return std::copysign (knee + r * std::tanh ((a - knee) / r), x);
    }
    float rnd() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) / 8388608.f - 1.f; }

    double quantise (double x, double L, double lmax, double lnMu)
    {
        const double dith = st.dither ? 0.5 * (rnd() + rnd()) : 0.0;
        if (st.mu <= 0.0)
        {
            const double q = std::floor (x * L + dith + 0.5);
            return std::max (-L, std::min (L - 1.0, q)) / L;
        }
        const double a = std::min (1.0, std::abs (x)), y = std::log1p (st.mu * a) / lnMu;      // companded: sign + magnitude codes
        const double q = std::max (0.0, std::min (L, std::floor (y * L + dith + 0.5)));
        const double back = (std::exp (q / L * lnMu) - 1.0) / st.mu;
        return std::copysign (std::min (back, lmax), x);
    }

    void updateCoefs()
    {
        dirty = false;
        static const double q2[1] = { 0.70710678 }, q4[2] = { 0.54119610, 1.30656296 }, q6[3] = { 0.51763809, 0.70710678, 1.93185165 };
        auto cascade = [&] (Bq* b, int maxN, int order, double fc)
        {
            for (int k = 0; k < maxN; ++k) b->on = false, ++b;
            b -= maxN;
            if (fc <= 0.0) return;
            fc = std::min (fc, 0.45 * fs);
            const double* q = order >= 6 ? q6 : order >= 4 ? q4 : q2; const int n = order >= 6 ? 3 : order >= 4 ? 2 : 1;
            for (int k = 0; k < n && k < maxN; ++k) b[k].lp (fc, q[k], fs);
        };
        const double aaFc = st.aaHz < 0.0 ? st.rateHz / 2.5 : st.aaHz;
        for (auto& c : ch) { cascade (c.aa, nAA, st.aaOrder, aaFc); cascade (c.out, nOut, st.outOrder, st.outHz); }
        const double fc = std::min (st.ssmHz, 0.4 * fs);
        gLad = 1.0 - std::exp (-2.0 * kPi * fc / (2.0 * fs));          // two sub-steps per sample
        kRes = 3.9 * st.ssmRes; kComp = 1.0 + 0.45 * kRes;
    }

    double fs = 44100.0, acc = 0.0, gDrive = 1, gOut = 1, gMix = 1, gLad = 0.1, kRes = 0, kComp = 1;
    uint32_t rng = 22222u; bool dirty = true; Settings st; std::array<Chan, 2> ch;
};
}
