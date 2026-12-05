# SP Master: put the whole project through a sampler

## Get the plugin (GitHub)
1. Make a new repository (or empty your old one).
2. Upload everything in this folder, keeping `Source/`, `.github/workflows/build.yml` and `CMakeLists.txt` in place. (`build.yml.txt` is only a spare copy.)
3. Open the Actions tab, wait about 2-5 minutes for the green tick, open the run, download the artifact **SP-Master-VST3**.
4. Unzip and copy `SP Master.vst3` into `C:\Program Files\Common Files\VST3`. Rescan in FL Studio.
5. Put it on the **Master** channel, last in the chain (or on a bus). It has no latency.

## How to use it
Click a machine at the top: every knob jumps to what that machine did. Then change anything you like. All knobs have notches; the lit tick is where the knob is, the orange dot is the factory default (SP-1200). Double-click a knob to return to the default. Mouse wheel steps one notch.

**Converter**
- INPUT DRIVE: level into the converter. More drive pushes the converter into clipping.
- SAMPLE RATE: 7.5 to 48 kHz. Everything above half this rate is thrown away or folded back as aliasing.
- BIT DEPTH: 4 to 16 bit. 12-bit linear is the SP-1200 and S9xx.
- COMPANDING: MPC60 style 12-bit non-linear storage. Fine steps for quiet sounds, coarse for loud ones. Mild / MPC60 / Strong / Extreme.
- NOISE FLOOR: hiss added after the converter.
- OUTPUT: output level.

**Filters**
- INPUT FILTER: the anti-aliasing filter before the converter. "Auto" follows the sample rate (rate / 2.5, as on the S950). FILTER SLOPE: 12, 24 or 36 dB per octave.
- OUTPUT FILTER: a reconstruction filter after the converter. **Off is the SP-1200 sound**: the held steps are not smoothed, which gives the bright, imaged top end.
- SSM FILTER (switch) with CUTOFF and RESONANCE: a four-pole resonant ladder filter in the spirit of the SSM2044 on channels 1 and 2 of the SP-1200.
- DRY / WET: parallel mix.

**Switches**: BYPASS, MONO (the SP-1200 was mono), SOFT CLIP (soft converter clipping instead of a hard wall), DITHER, LIMITER (soft safety limiter at the output so the master never goes over 0 dBFS).

## What is documented and what is estimated
Documented (from the sources below):
- SP-1200: 12-bit linear, 26.04 kHz, drop-sample pitch shifting, no reconstruction filter (deliberately), analog low-pass filters at the input and output, dynamic SSM2044 filters on channels 1 and 2.
- SP-12: same design at 27.5 kHz.
- MPC60: 40 kHz, 16-bit converters, samples stored as 12-bit non-linear data, recorded at 14-bit resolution, about 18 kHz frequency response.
- MPC3000: 16-bit linear, 44.1 kHz (the manual lists these as the changes from the MPC60's 12-bit non-linear, 40 kHz).
- S950: 12-bit linear, 7.5 to 48 kHz, bandwidth = sample rate / 2.5 (19.2 kHz at 48 kHz, 3 kHz at 7.5 kHz). S900: 12-bit, 7.5 to 40 kHz, 16 kHz maximum bandwidth.

Estimated, because I found no published figure:
- The SP-1200 input filter at about 10 kHz, 4th order.
- The exact MPC60 companding curve. It is modelled as a mu-law style curve with mu = 10, chosen so quiet sounds get the 14-bit resolution the MPC60 recorded at while loud sounds get about 11-bit steps.
- MPC60 filter at 18 kHz both sides, and the S950 / S900 filter shapes (the S950 6th-order Butterworth comes from a plugin maker's description of the hardware, not from Akai).
- Noise floors (the numbers are RMS levels relative to full scale, chosen to sit near each machine's resolution).
- The ladder filter is not a circuit-level SSM2044 model.
If you have service-manual figures that differ, tell me and I will change the numbers.

## How it is built (all measured in tests)
Input trim, anti-alias filter, converter clip, cubic read of the signal at each capture instant of the machine's clock, quantiser (linear or companded), zero-order hold, noise, optional output filter, optional ladder filter, output level, limiter, dry/wet.
Tests passed: bypass is bit-exact; 8, 12 and 16-bit quantisation noise matches 6.02N + 1.76 dB; a 15 kHz tone at 26.04 kHz folds to 11.04 kHz without the input filter and is about 26 dB lower with it; the 5 kHz hold image at 21.04 kHz is there with no output filter and gone with one; 1 kHz passes at unity; works at 44.1, 48, 88.2 and 96 kHz hosts; stable with resonance at 90 %.
Not tested here: the actual Windows build, FL Studio, and how it sounds by ear.

## Sources
- E-mu SP-1200 (Wikipedia and Rossum Electro-Music reissue specifications): wikipedia.org/wiki/SP-1200, rossum-electro.com/products/sp-1200
- MPC60 specification list from the 1988 Keyboard review, quoted at cdm.link/akais-mpc-sample-vs-original-mpc60
- MPC3000 manual, "What's different from the MPC60": manualslib.com/manual/207365/Akai-Mpc-3000.html
- Akai S950 specifications: vintagedigital.com.au, musicradar.com/news/akai-s950-review, Sound On Sound S950 review at muzines.co.uk
- S950 bandwidth = rate / 2.5: mpc-forums.com/viewtopic.php?p=1816059
- S900 specifications: vintagesynth.com/akai/s900
