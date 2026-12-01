#pragma once

// Regelkern von thisismade Orange VCA-1: Kompressor mit nachgeschaltetem Limiter auf einem
// gemeinsamen Stellglied. Reines C++ ohne JUCE, damit sich die Audio-Eigenschaften
// unabhaengig vom Plugin pruefen lassen (tests/DspTests.cpp).

#include <algorithm>
#include <cmath>

namespace ovca
{
    /** Pegelbezug: 0 VU = +4 dBu = -18 dBFS, also dBFS = dBu - 22. */
    constexpr float dbuToDbfs = -22.0f;

    constexpr int numRatios = 6;
    constexpr float ratios[numRatios] = { 1.5f, 2.0f, 3.0f, 5.0f, 7.0f, 10.0f };

    constexpr float kneeDb = 10.0f;              // weiches Knie, fest
    constexpr float detectorHoldSec = 0.02f;     // Spitzenwert-Detektor: Anstieg sofort, Abfall 20 ms
    constexpr float limiterReleaseSec = 0.1f;    // Limiter: Attack sofort, Release fest
    constexpr float offReleaseSec = 0.05f;       // Ausklingen nach dem Ausschalten

    // Auto-Release: je tiefer die Regelung, desto laenger die Rueckstellzeit
    constexpr float autoBaseSec = 0.1f;
    constexpr float autoPerDbSec = 0.15f;
    constexpr float autoMaxSec = 4.0f;

    // Sehr schwache Kennlinienkruemmung des Stellglieds (k2 und k3 bei Vollaussteuerung)
    constexpr float vcaEven = 3.8e-5f;
    constexpr float vcaOdd = 1.9e-4f;

    inline float toDb (float gain)      { return gain > 1.0e-6f ? 20.0f * std::log10 (gain) : -120.0f; }
    inline float toGain (float db)      { return std::pow (10.0f, db * 0.05f); }

    /** Koeffizient eines Tiefpasses erster Ordnung mit der Zeitkonstante seconds. */
    inline float coef (float seconds, double sampleRate)
    {
        return 1.0f - std::exp (-1.0f / (std::max (1.0e-5f, seconds) * (float) sampleRate));
    }

    /** Statische Kennlinie: Gain Reduction in dB (positiv) fuer einen Pegel in dB. */
    inline float staticGr (float levelDb, float thresholdDb, float ratio, float knee = kneeDb)
    {
        const float slope = 1.0f - 1.0f / ratio;
        const float over = levelDb - thresholdDb;
        if (2.0f * over >= knee)
            return slope * over;
        if (2.0f * over > -knee)
            return slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
        return 0.0f;
    }

    struct Coefs
    {
        double sampleRate = 48000.0;
        float thresholdDb = 0.0f;      // dBFS
        float ratio = 3.0f;
        float attack = 1.0f;           // Koeffizienten, siehe coef()
        float release = 1.0f;
        float offRelease = 1.0f;
        float limThresholdDb = 0.0f;   // dBFS
        float limRelease = 1.0f;
        float detDecay = 0.0f;         // Faktor je Abtastwert fuer den Abfall des Detektors
        bool autoRelease = false;
        bool compIn = true;
        bool limIn = false;

        void setTimes (float attackSec, float releaseSec, double fs)
        {
            sampleRate = fs;
            attack = coef (attackSec, fs);
            release = coef (releaseSec, fs);
            offRelease = coef (offReleaseSec, fs);
            limRelease = coef (limiterReleaseSec, fs);
            detDecay = 1.0f - coef (detectorHoldSec, fs);
        }
    };

    struct State
    {
        float det = 0.0f;    // Spitzenwert des Steuersignals (linear)
        float comp = 0.0f;   // Gain Reduction des Kompressors in dB
        float lim = 0.0f;    // zusaetzliche Gain Reduction des Limiters in dB
        void reset() { det = comp = lim = 0.0f; }
    };

    /** Ein Abtastwert Regelung.
        keyPeak: Betrag des Steuersignals (Eingang oder Key), sigPeak: Betrag des Nutzsignals.
        Rueckgabe: Gesamtverstaerkung in dB (Makeup minus Kompressor minus Limiter). */
    inline float step (State& s, const Coefs& c, float keyPeak, float sigPeak, float makeupDb)
    {
        // Kompressor: Spitzenwert-Detektor, Kennlinie, dann Attack/Release im dB-Bereich
        s.det = std::max (keyPeak, s.det * c.detDecay);
        if (! (s.det > 1.0e-9f))   // auch NaN
            s.det = 0.0f;
        const float target = c.compIn ? std::min (staticGr (toDb (s.det), c.thresholdDb, c.ratio), 60.0f) : 0.0f;
        if (target > s.comp)
        {
            s.comp += c.attack * (target - s.comp);
        }
        else
        {
            float r = c.offRelease;
            if (c.compIn)
            {
                r = c.release;
                if (c.autoRelease)
                {
                    const float seconds = std::min (autoMaxSec, autoBaseSec + autoPerDbSec * s.comp);
                    r = std::min (1.0f, 1.0f / (seconds * (float) c.sampleRate));
                }
            }
            s.comp += r * (target - s.comp);
        }
        if (! std::isfinite (s.comp) || (target == 0.0f && s.comp < 1.0e-5f))
            s.comp = 0.0f;

        // Limiter: sieht den Pegel hinter Kompressor und Makeup, Verhaeltnis unendlich
        float limTarget = 0.0f;
        if (c.limIn)
            limTarget = std::min (80.0f, std::max (0.0f, toDb (sigPeak) + makeupDb - s.comp - c.limThresholdDb));
        if (limTarget >= s.lim)
            s.lim = limTarget;
        else
            s.lim += (c.limIn ? c.limRelease : c.offRelease) * (limTarget - s.lim);
        if (! std::isfinite (s.lim) || (limTarget == 0.0f && s.lim < 1.0e-5f))
            s.lim = 0.0f;

        return makeupDb - s.comp - s.lim;
    }

    /** Kennlinie des Stellglieds: nahezu linear, mit sehr kleinem k2/k3-Anteil. */
    inline float vcaShape (float x)
    {
        const float v = std::max (-4.0f, std::min (4.0f, x));
        return x + vcaEven * v * v - vcaOdd * v * v * v;
    }
}
