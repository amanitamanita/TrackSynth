#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include "PitchTracker.h"

struct SynthParams
{
    float mix = 0.6f, subMix = 0.3f, cutoff = 0.45f, resonance = 0.3f, envAmt = 0.4f, mod = 0.0f;
    float sens = 0.5f, glide = 0.1f, pulseWidth = 0.5f, drive = 0.2f, lfoRate = 2.0f;
    float attackMs = 5.0f, releaseMs = 200.0f, levelDb = 0.0f;
    int shape = 0;        // 0 Saw, 1 Square, 2 Triangle
    int octave = 0;       // -1, 0, +1
    int filterType = 0;   // 0 LP, 1 BP, 2 HP, 3 Notch
    int distType = 0;     // 0 Off, 1 Soft Clip, 2 Foldback, 3 Gated Fuzz
    int lfoShape = 0;     // 0 Sine, 1 Triangle, 2 Sample&Hold
    int lfoTarget = 0;    // 0 Cutoff, 1 Pitch, 2 Amp, 3 PWM
    bool voice = false;   // adds octave-up + detuned oscillators
};

class TrackSynthEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        tracker.prepare (sampleRate);
        for (auto* s : { &mixS, &subS, &cutS, &resS, &driveS, &levelS })
            s->reset (sampleRate, 0.02);
        mixS.setCurrentAndTargetValue (params.mix);
        subS.setCurrentAndTargetValue (params.subMix);
        cutS.setCurrentAndTargetValue (params.cutoff);
        resS.setCurrentAndTargetValue (params.resonance);
        driveS.setCurrentAndTargetValue (params.drive);
        levelS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.levelDb));
        followAtk = coef (0.5f);
        followRel = coef (60.0f);
        fEnvAtk   = coef (3.0f);
        reset();
        setParams (params);
    }

    void reset()
    {
        tracker.reset();
        follower = 0; gate = false; needSnap = true; ampEnv = 0; fEnv = 0;
        curLog2 = std::log2 (55.0f); targetLog2 = curLog2;
        p1 = p2 = p3 = pSub1 = pSub2 = 0.0; lfoPhase = 0.0; lfoSH = 0.0f; lfoSmooth = 0.0f;
        for (auto& f : filt) f = {};
        dcX = dcY = 0.0f;
    }

    void setParams (const SynthParams& p)
    {
        params = p;
        mixS.setTargetValue (p.mix);
        subS.setTargetValue (p.subMix);
        cutS.setTargetValue (p.cutoff);
        resS.setTargetValue (p.resonance);
        driveS.setTargetValue (p.drive);
        levelS.setTargetValue (juce::Decibels::decibelsToGain (p.levelDb));
        octMul   = p.octave < 0 ? 0.5f : (p.octave > 0 ? 2.0f : 1.0f);
        glideC   = 1.0f - std::exp (-1.0f / (float) (fs * (0.002 + (double) p.glide * p.glide * 0.4)));
        ampAtk   = coef (p.attackMs);
        ampRel   = coef (p.releaseMs);
        fEnvRel  = coef (juce::jmax (20.0f, p.releaseMs));
        lfoInc   = (double) p.lfoRate / fs;
    }

    // in: mono input sample. Returns the wet (synth) sample; dryGain is the gain for the dry path.
    float process (float in, float& dryGain)
    {
        tracker.push (in);

        // ---- envelope follower + gate ----
        const float a = std::abs (in);
        const float c = a > follower ? followAtk : followRel;
        follower = c * follower + (1.0f - c) * a;

        const float thr = juce::Decibels::decibelsToGain (juce::jmap (params.sens, 0.0f, 1.0f, -24.0f, -62.0f));
        if (! gate && follower > thr)       { gate = true; tracker.invalidate(); needSnap = true; }
        else if (gate && follower < thr * 0.5f) gate = false;

        if (gate && tracker.hasFrequency())
        {
            targetLog2 = std::log2 (tracker.getFrequency() * octMul);
            if (needSnap) { curLog2 = targetLog2; needSnap = false; }
        }
        const bool active = gate && tracker.hasFrequency();
        curLog2 += glideC * (targetLog2 - curLog2);

        // ---- amplitude and filter envelopes ----
        const float ampTarget = active ? 1.0f : 0.0f;
        const float ca = ampTarget > ampEnv ? ampAtk : ampRel;
        ampEnv = ca * ampEnv + (1.0f - ca) * ampTarget;

        const float fTarget = juce::jlimit (0.0f, 1.0f, follower * 6.0f);
        const float cf = fTarget > fEnv ? fEnvAtk : fEnvRel;
        fEnv = cf * fEnv + (1.0f - cf) * fTarget;

        // ---- LFO ----
        lfoPhase += lfoInc;
        if (lfoPhase >= 1.0)
        {
            lfoPhase -= 1.0;
            lfoSH = rng.nextFloat() * 2.0f - 1.0f;
        }
        float lfo = 0.0f;
        switch (params.lfoShape)
        {
            case 0:  lfo = std::sin ((float) (lfoPhase * juce::MathConstants<double>::twoPi)); break;
            case 1:  lfo = 4.0f * std::abs ((float) lfoPhase - 0.5f) - 1.0f; break;
            default: lfoSmooth += 0.01f * (lfoSH - lfoSmooth); lfo = lfoSmooth; break;
        }
        const float lfoD = lfo * params.mod;

        // ---- oscillators ----
        float semis = 0.0f, pw = params.pulseWidth, tremolo = 1.0f, cutLfoOct = 0.0f;
        switch (params.lfoTarget)
        {
            case 0: cutLfoOct = lfoD * 2.5f; break;
            case 1: semis = lfoD * 2.0f; break;
            case 2: tremolo = 1.0f - 0.5f * params.mod * (0.5f + 0.5f * lfo); break;
            default: pw = juce::jlimit (0.05f, 0.95f, pw + lfoD * 0.4f); break;
        }
        const float f0 = std::exp2 (curLog2) * std::exp2 (semis / 12.0f);

        float osc = osc1 (p1, f0, params.shape, pw);
        if (params.voice)
        {
            osc += 0.6f * osc1 (p2, f0 * 2.0f, params.shape, pw)
                 + 0.7f * osc1 (p3, f0 * 1.0045f, params.shape, pw);
            osc *= 0.5f;
        }
        else osc *= 0.8f;

        // ---- distortion (pre-filter) ----
        const float dr = driveS.getNextValue();
        const float g = 1.0f + dr * dr * 40.0f;
        float y = osc;
        switch (params.distType)
        {
            case 1: y = std::tanh (osc * g) * (0.9f / (1.0f + dr * 0.5f)); break;
            case 2: y = std::sin (juce::MathConstants<float>::halfPi * osc * g * 0.8f) * 0.9f; break;
            case 3:
            {
                const float v = osc * g * 2.0f;
                const float clipped = v > 0.0f ? juce::jmin (v, 0.7f) : juce::jmax (v * 0.8f, -0.9f);
                y = clipped * juce::jlimit (0.0f, 1.0f, (ampEnv - 0.1f) * 5.0f);
                break;
            }
            default: break;
        }

        // ---- filter (two cascaded TPT state-variable stages) ----
        const float cutN = cutS.getNextValue();
        const float res  = resS.getNextValue();
        float oct = params.envAmt * fEnv * 5.0f + cutLfoOct + 0.5f * (curLog2 - 5.9542f); // keytrack
        float fc = 40.0f * std::pow (300.0f, cutN) * std::exp2 (oct);
        fc = juce::jlimit (20.0f, 0.45f * (float) fs, fc);
        const float gF = std::tan (juce::MathConstants<float>::pi * fc / (float) fs);
        const float k1 = juce::jmap (res * res, 2.0f, 0.06f);
        float s = filt[0].tick (y, gF, k1, params.filterType);
        s = filt[1].tick (s, gF, 1.2f, params.filterType);

        // ---- sub oscillators (post-filter, "Sub Mix") ----
        const float subF = f0 * 0.5f;
        pSub1 += (double) subF / fs; if (pSub1 >= 1.0) pSub1 -= 1.0;
        pSub2 += (double) subF * 0.5 / fs; if (pSub2 >= 1.0) pSub2 -= 1.0;
        const float sub1 = std::tanh (1.8f * std::sin ((float) (pSub1 * juce::MathConstants<double>::twoPi))) * 0.55f;
        const float sub2 = std::sin ((float) (pSub2 * juce::MathConstants<double>::twoPi)) * 0.75f;
        const float subOut = (sub1 * 0.6f + sub2 * 0.8f) * subS.getNextValue();

        const float dyn = 0.4f + 0.6f * fTarget;
        float wet = (s * dyn + subOut) * ampEnv * tremolo * levelS.getNextValue();

        // DC blocker
        const float yDc = wet - dcX + 0.995f * dcY;
        dcX = wet; dcY = yDc;
        wet = juce::jlimit (-2.0f, 2.0f, yDc);

        const float m = mixS.getNextValue();
        dryGain = std::cos (m * juce::MathConstants<float>::halfPi);
        return wet * std::sin (m * juce::MathConstants<float>::halfPi) * 0.5f;
    }

private:
    struct SVF
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        float tick (float v0, float g, float k, int type)
        {
            const float a1 = 1.0f / (1.0f + g * (g + k));
            const float a2 = g * a1, a3 = g * a2;
            const float v3 = v0 - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            const float low = v2, band = v1 * k, high = v0 - k * v1 - v2;
            switch (type) { case 1: return band; case 2: return high; case 3: return low + high; default: return low; }
        }
    };

    static float polyBlep (double t, double dt)
    {
        if (t < dt)       { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    float osc1 (double& ph, float freq, int shape, float pw) const
    {
        const double dt = juce::jmin (0.45, (double) freq / fs);
        ph += dt; if (ph >= 1.0) ph -= 1.0;
        switch (shape)
        {
            case 1:
            {
                double ph2 = ph + 1.0 - (double) pw; if (ph2 >= 1.0) ph2 -= 1.0;
                return (ph < (double) pw ? 1.0f : -1.0f) + polyBlep (ph, dt) - polyBlep (ph2, dt);
            }
            case 2:  return (float) (4.0 * std::abs (ph - 0.5) - 1.0);
            default: return (float) (2.0 * ph - 1.0) - polyBlep (ph, dt);
        }
    }

    float coef (float ms) const { return std::exp (-1.0f / (juce::jmax (0.01f, ms) * 0.001f * (float) fs)); }

    SynthParams params;
    PitchTracker tracker;
    juce::SmoothedValue<float> mixS, subS, cutS, resS, driveS, levelS;
    juce::Random rng;
    SVF filt[2];
    double fs = 44100.0;
    double p1 = 0, p2 = 0, p3 = 0, pSub1 = 0, pSub2 = 0, lfoPhase = 0, lfoInc = 0.0;
    float follower = 0, followAtk = 0, followRel = 0, ampEnv = 0, ampAtk = 0, ampRel = 0;
    float fEnv = 0, fEnvAtk = 0, fEnvRel = 0, glideC = 0.01f, octMul = 1.0f;
    float curLog2 = 5.78f, targetLog2 = 5.78f, lfoSH = 0, lfoSmooth = 0, dcX = 0, dcY = 0;
    bool gate = false, needSnap = true;
};
