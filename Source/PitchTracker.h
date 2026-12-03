#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

// Monophonic pitch tracker (YIN algorithm) tuned for bass: ~30 Hz - 700 Hz.
class PitchTracker
{
public:
    void prepare (double sampleRate)
    {
        decim   = std::max (1, (int) std::lround (sampleRate / 12000.0));
        dfs     = sampleRate / (double) decim;
        minTau  = std::max (2, (int) (dfs / 700.0));
        maxTau  = (int) (dfs / 30.0);
        window  = 384;
        hop     = 48;
        const size_t len = (size_t) (window + maxTau + 2);
        ring.assign (len, 0.0f);
        linear.assign (len, 0.0f);
        cmnd.assign ((size_t) maxTau + 2, 1.0f);
        lpCoef = 1.0f - std::exp (-2.0f * 3.14159265f * 900.0f / (float) sampleRate);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        writePos = 0; hopCount = 0; accCount = 0; acc = 0.0f; lp1 = lp2 = 0.0f;
        freq = 0.0f; hasFreq = false; pending = 0.0f; pendingCount = 0;
    }

    // Forget the current pitch (call on note onset so we lock to the new note).
    void invalidate() { hasFreq = false; pendingCount = 0; }

    void push (float x)
    {
        lp1 += lpCoef * (x - lp1);
        lp2 += lpCoef * (lp1 - lp2);
        acc += lp2;
        if (++accCount >= decim)
        {
            ring[(size_t) writePos] = acc / (float) decim;
            acc = 0.0f; accCount = 0;
            writePos = (writePos + 1) % (int) ring.size();
            if (++hopCount >= hop) { hopCount = 0; analyse(); }
        }
    }

    float getFrequency() const { return freq; }
    bool  hasFrequency() const { return hasFreq; }

private:
    void analyse()
    {
        const int len = (int) ring.size();
        for (int i = 0; i < len; ++i)
            linear[(size_t) i] = ring[(size_t) ((writePos + i) % len)];

        const float* x = linear.data() + 1;   // newest data
        float energy = 0.0f;
        for (int j = maxTau; j < maxTau + window; ++j) energy += x[j] * x[j];
        if (energy / (float) window < 1.0e-8f) return;

        float running = 0.0f;
        cmnd[0] = 1.0f;
        for (int tau = 1; tau <= maxTau; ++tau)
        {
            float d = 0.0f;
            for (int j = 0; j < window; ++j)
            {
                const float diff = x[j] - x[j + tau];
                d += diff * diff;
            }
            running += d;
            cmnd[(size_t) tau] = running > 1.0e-12f ? d * (float) tau / running : 1.0f;
        }

        int best = -1;
        for (int tau = minTau; tau < maxTau; ++tau)
        {
            if (cmnd[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < maxTau && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0) return;

        float t = (float) best;
        if (best > 1 && best < maxTau - 1)
        {
            const float s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
            const float denom = s0 + s2 - 2.0f * s1;
            if (std::abs (denom) > 1.0e-9f) t += 0.5f * (s0 - s2) / denom;
        }
        const float f = (float) (dfs / (double) t);

        if (! hasFreq)
        {
            freq = f; hasFreq = true; pendingCount = 0;
            return;
        }

        const float ratio = f / freq;
        if (ratio > 0.84f && ratio < 1.19f)
        {
            freq += 0.6f * (f - freq);          // small change: smooth
            pendingCount = 0;
        }
        else                                      // large jump: require 2 agreeing estimates
        {
            if (pendingCount > 0 && std::abs (f / pending - 1.0f) < 0.05f)
            {
                if (++pendingCount >= 2) { freq = f; pendingCount = 0; }
            }
            else { pending = f; pendingCount = 1; }
        }
    }

    std::vector<float> ring, linear, cmnd;
    double dfs = 12000.0;
    int decim = 4, minTau = 17, maxTau = 400, window = 384, hop = 48;
    int writePos = 0, hopCount = 0, accCount = 0, pendingCount = 0;
    float acc = 0.0f, lp1 = 0.0f, lp2 = 0.0f, lpCoef = 0.1f;
    float freq = 0.0f, pending = 0.0f;
    bool hasFreq = false;
};
