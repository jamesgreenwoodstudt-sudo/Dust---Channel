#pragma once

// DS-93 channel strip engine, modelled on an early-90s British console channel
// from its published block diagram and specifications:
//   Line gain -20..+30 dB  ->  3-band EQ (LF 60 Hz, MF 1.8 kHz Q 0.8, HF 12 kHz, +/-16 dB, cut switch)
//   -> output parametric (30 Hz-1.2 kHz, x10 to 12 kHz, Q 0.35-10, range +/-10 dB wide to +/-29 dB narrow)
//   -> fader with +10 dB make-up amp -> pan
// Every op-amp stage clips where a +/-17 V rail desk would, with the real noise floor.
// Assumptions where the documents are silent: LF and HF are gentle shelves, MF is a fixed peak.

#include <cmath>
#include <array>
#include <algorithm>

namespace ds
{

constexpr float pi = 3.14159265358979f;

// RBJ biquad, transposed direct form II
class Biquad
{
public:
    void reset() { z1 = z2 = 0.0f; }

    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setPeak (float sr, float f, float q, float db)
    {
        const float A = std::pow (10.0f, db / 40.0f);
        const float w = 2.0f * pi * f / sr, alpha = std::sin (w) / (2.0f * q), c = std::cos (w);
        set (1 + alpha * A, -2 * c, 1 - alpha * A, 1 + alpha / A, -2 * c, 1 - alpha / A);
    }

    void setLowShelf (float sr, float f, float q, float db)
    {
        const float A = std::pow (10.0f, db / 40.0f);
        const float w = 2.0f * pi * f / sr, c = std::cos (w), alpha = std::sin (w) / (2.0f * q);
        const float s = 2.0f * std::sqrt (A) * alpha;
        set (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
             (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }

    void setHighShelf (float sr, float f, float q, float db)
    {
        const float A = std::pow (10.0f, db / 40.0f);
        const float w = 2.0f * pi * f / sr, c = std::cos (w), alpha = std::sin (w) / (2.0f * q);
        const float s = 2.0f * std::sqrt (A) * alpha;
        set (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
             (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }

private:
    void set (float nb0, float nb1, float nb2, float na0, float na1, float na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }

    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

struct Settings
{
    float gainDb = 0.0f;
    bool  eqIn = true;
    float hfDb = 0.0f, mfDb = 0.0f, lfDb = 0.0f;
    bool  paraIn = false;
    float paraFreq = 300.0f;     // already includes the x10 range
    float paraQ = 1.0f;
    float paraAmount = 0.0f;     // -1..+1 of the available range
};

// Available parametric range follows Q: +/-10 dB at Q 0.35, +/-29 dB at Q 10
inline float paraRangeDb (float q)
{
    const float t = std::log (std::clamp (q, 0.35f, 10.0f) / 0.35f) / std::log (10.0f / 0.35f);
    return 10.0f + 19.0f * t;
}

class Channel
{
public:
    // Digital calibration: -18 dBFS = +4 dBu, so the +/-17 V rails clip at about +1 dBFS peak
    static constexpr float clipLevel = 1.12f;
    static constexpr float clipWarn  = clipLevel * 0.631f;   // LED fires 4 dB before clip

    void prepare (float sampleRate) { sr = sampleRate; reset(); }
    void reset() { lf.reset(); mf.reset(); hf.reset(); para.reset(); }

    void update (const Settings& s)
    {
        set = s;
        gain = std::pow (10.0f, s.gainDb / 20.0f);
        lf.setLowShelf (sr, 250.0f, 0.5f, s.lfDb);      // broad shelf: about 15 dB of a 16 dB setting at 60 Hz
        mf.setPeak (sr, 1800.0f, 0.8f, s.mfDb);
        hf.setHighShelf (sr, 3000.0f, 0.5f, s.hfDb);   // broad shelf: about 15 dB of a 16 dB setting at 12 kHz
        const float f = std::min (s.paraFreq, 0.45f * sr);
        para.setPeak (sr, f, std::clamp (s.paraQ, 0.35f, 10.0f), s.paraAmount * paraRangeDb (s.paraQ));
    }

    // Everything up to (not including) the fader
    float processPreFader (float x, bool& warn)
    {
        x = opamp (x * gain, warn);                       // input amp
        if (set.eqIn)
            x = opamp (hf.process (mf.process (lf.process (x))), warn);   // EQ amp
        if (set.paraIn)
            x = opamp (para.process (x), warn);
        return x;
    }

    // Fader + 10 dB make-up amp (faderGain already includes the +10 dB)
    static float processPostFader (float x, float faderGain, bool& warn) { return opamp (x * faderGain, warn); }

    // Op-amp output stage: linear until close to the rails, then a fast but rounded clip
    static float opamp (float x, bool& warn)
    {
        const float a = std::abs (x);
        if (a > clipWarn) warn = true;
        constexpr float knee = clipLevel * 0.9f;
        if (a <= knee) return x;
        const float y = knee + (clipLevel - knee) * std::tanh ((a - knee) / (clipLevel - knee));
        return std::copysign (y, x);
    }

private:
    float sr = 48000.0f;
    float gain = 1.0f;
    Settings set;
    Biquad lf, mf, hf, para;
};

// Input-referred noise from the spec sheet (line input -102 dBu EIN, EQ floor -97 dBu),
// converted to digital level with +4 dBu = -18 dBFS
inline float noiseRms (float gainDb, bool eqIn)
{
    const float ein = -102.0f - 30.0f + gainDb;                 // -102 dBu is at max gain (+30)
    const float floorDb = eqIn ? -97.0f : -100.0f;
    const float dBu = 10.0f * std::log10 (std::pow (10.0f, ein / 10.0f) + std::pow (10.0f, floorDb / 10.0f));
    return std::pow (10.0f, (dBu - 22.0f) / 20.0f);
}

} // namespace ds
