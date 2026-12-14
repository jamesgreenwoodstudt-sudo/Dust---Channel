# Dust Desk DS-93

An early-90s British console channel strip, built from the Studiomaster Star System's
published block diagram and specification sheet (1993). Audio Unit (Logic Pro), VST3 and Standalone.

## Controls

**Input / EQ**
- **Gain**: -20 to +30 dB (the desk's Line A range)
- **EQ In**: switches the channel EQ in or out
- **HF 12k, MF 1k8, LF 60**: ±16 dB each

**Channel**
- **On**: channel on/off
- **Clip** LED: lights 4 dB before any stage clips, like the original
- **Fader**: long-throw style, off to +10 dB (the desk's +10 dB make-up amp)
- **Pan**: constant-power pan for mono tracks, balance for stereo tracks

**Output parametric** (the desk's master-section parametric)
- **EQ In**, **Freq** 30 Hz to 1.2 kHz, **x10** for 300 Hz to 12 kHz, **Q** 0.35 to 10
- **Boost/Cut**: the available range depends on Q, as on the desk:
  ±10 dB when wide (Q 0.35), up to ±29 dB when narrow (Q 10). The readout shows the range and the current boost or cut.

**Meter**: 16-LED bargraph in VU, where 0 VU = -18 dBFS.

## How it's modelled

- Level calibration: 0 VU (+4 dBu) = -18 dBFS. Every op-amp stage clips where a ±17 V rail desk
  would, at about +1 dBFS peak. Below that it's very clean, as the spec sheet says
  (0.004% distortion at +10 dBu). Push the gain or the EQ hard and it starts to clip.
- Noise floor from the spec sheet (line input EIN, EQ noise).
- 2x oversampling so the clipping stays analogue-smooth.

**Assumptions** (the documents don't say): the low and high bands are broad shelves
(they measure about 15 dB at 60 Hz and 12 kHz with the knob at +16), and the mid band is a fixed
1.8 kHz peak with Q 0.8.

Double-click any control to reset it. Hover to see its value.

## Building on GitHub

Same as Dust Bus and Dust Verb: new repository, upload this folder's contents, create
`.github/workflows/build.yml` from the copy in `.github/workflows`, then download DustDesk-AU from the run.
