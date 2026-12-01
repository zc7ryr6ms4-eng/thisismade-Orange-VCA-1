// Pruefung des Regelkerns (Source/Dynamics.h) ohne JUCE und ohne Host.
// Bauen: g++ -std=c++17 -O2 tests/DspTests.cpp -o dsp_tests && ./dsp_tests
// Rueckgabewert 0 = alle Pruefungen bestanden.

#include "../Source/Dynamics.h"

#include <cstdio>
#include <vector>

namespace
{
    int failures = 0, checks = 0;
    const double pi = 3.14159265358979323846;

    void check (bool ok, const char* what, double expected, double measured)
    {
        ++checks;
        if (! ok)
            ++failures;
        std::printf ("%s  %-58s soll %10.4f  ist %10.4f\n", ok ? "ok  " : "FAIL", what, expected, measured);
    }

    bool near (double a, double b, double tol) { return std::abs (a - b) <= tol; }

    /** Anteil der Harmonischen 2 bis 6 an der Grundwelle, in Prozent. */
    double thdPercent (const std::vector<double>& x, double freq, double fs)
    {
        auto mag = [&] (double f)
        {
            double re = 0.0, im = 0.0;
            for (size_t i = 0; i < x.size(); ++i)
            {
                re += x[i] * std::cos (2.0 * pi * f * (double) i / fs);
                im += x[i] * std::sin (2.0 * pi * f * (double) i / fs);
            }
            return std::sqrt (re * re + im * im);
        };
        double sum = 0.0;
        for (int h = 2; h <= 6; ++h)
        {
            const double m = mag (freq * h);
            sum += m * m;
        }
        return 100.0 * std::sqrt (sum) / mag (freq);
    }

    void testStaticCurve()
    {
        char name[96];
        for (int r = 0; r < ovca::numRatios; ++r)
        {
            const float ratio = ovca::ratios[r];
            const float expected = 20.0f * (1.0f - 1.0f / ratio);
            std::snprintf (name, sizeof name, "Kennlinie %.1f:1, 20 dB ueber Threshold", (double) ratio);
            check (near (ovca::staticGr (-10.0f, -30.0f, ratio), expected, 1.0e-4), name, expected, ovca::staticGr (-10.0f, -30.0f, ratio));
        }
        check (ovca::staticGr (-35.0f, -30.0f, 3.0f) == 0.0f, "unter dem Knie keine Regelung", 0.0, ovca::staticGr (-35.0f, -30.0f, 3.0f));
        // Am Threshold selbst regelt das weiche Knie schon leicht: slope * knee / 8
        const float atThr = (1.0f - 1.0f / 3.0f) * ovca::kneeDb / 8.0f;
        check (near (ovca::staticGr (-30.0f, -30.0f, 3.0f), atThr, 1.0e-4), "weiches Knie: leichte Regelung am Threshold", atThr, ovca::staticGr (-30.0f, -30.0f, 3.0f));
        // Knie geht stetig in die Gerade ueber
        const float a = ovca::staticGr (-25.001f, -30.0f, 3.0f), b = ovca::staticGr (-24.999f, -30.0f, 3.0f);
        check (near (a, b, 0.01), "Knie geht stetig in die Gerade ueber", a, b);
    }

    void testTimes()
    {
        char name[96];
        const float attacks[] = { 0.0003f, 0.01f, 0.09f };
        const float releases[] = { 0.1f, 1.0f, 4.0f };
        for (double fs : { 44100.0, 96000.0 })
        {
            for (float attack : attacks)
            {
                ovca::Coefs c;
                c.thresholdDb = -30.0f;
                c.ratio = 10.0f;
                c.setTimes (attack, 1.0f, fs);
                ovca::State s;
                const float key = ovca::toGain (-10.0f);
                const float target = ovca::staticGr (-10.0f, -30.0f, 10.0f);
                const int n = (int) std::lround (attack * fs);
                for (int i = 0; i < n; ++i)
                    ovca::step (s, c, key, key, 0.0f);
                std::snprintf (name, sizeof name, "Attack %.1f ms bei %.0f Hz: 63 %% nach der Zeit", (double) attack * 1000.0, fs);
                check (near (s.comp / target, 0.632, 0.02), name, 0.632, s.comp / target);
            }
            for (float release : releases)
            {
                ovca::Coefs c;
                c.thresholdDb = -30.0f;
                c.ratio = 10.0f;
                c.setTimes (0.001f, release, fs);
                ovca::State s;
                s.comp = 12.0f;
                const int n = (int) std::lround (release * fs);
                for (int i = 0; i < n; ++i)
                    ovca::step (s, c, 0.0f, 0.0f, 0.0f);
                std::snprintf (name, sizeof name, "Release %.1f s bei %.0f Hz: 37 %% nach der Zeit", (double) release, fs);
                check (near (s.comp / 12.0, 0.368, 0.01), name, 0.368, s.comp / 12.0);
            }
        }
    }

    double autoHalfTime (float startGr, double fs)
    {
        ovca::Coefs c;
        c.thresholdDb = -30.0f;
        c.autoRelease = true;
        c.setTimes (0.001f, 0.1f, fs);
        ovca::State s;
        s.comp = startGr;
        int n = 0;
        while (s.comp > startGr * 0.5f && n < (int) (20.0 * fs))
        {
            ovca::step (s, c, 0.0f, 0.0f, 0.0f);
            ++n;
        }
        return n / fs;
    }

    void testAutoRelease()
    {
        const double shallow = autoHalfTime (2.0f, 48000.0), deep = autoHalfTime (12.0f, 48000.0);
        check (deep > 2.0 * shallow, "Auto-Release: tiefe Regelung erholt sich langsamer", shallow, deep);
        check (shallow > 0.1 && shallow < 0.5, "Auto-Release: 2 dB halbiert in 0,1 bis 0,5 s", 0.25, shallow);
        check (deep > 0.5 && deep < 2.5, "Auto-Release: 12 dB halbiert in 0,5 bis 2,5 s", 1.0, deep);
        check (near (autoHalfTime (2.0f, 96000.0), shallow, 0.01), "Auto-Release unabhaengig von der Abtastrate", shallow, autoHalfTime (2.0f, 96000.0));
    }

    void testLimiter()
    {
        const double fs = 48000.0;
        ovca::Coefs c;
        c.compIn = false;
        c.limIn = true;
        c.limThresholdDb = -12.0f;
        c.setTimes (0.01f, 0.4f, fs);
        ovca::State s;
        float peak = 0.0f, grMax = 0.0f;
        for (int i = 0; i < 48000; ++i)
        {
            const float x = (float) std::sin (2.0 * pi * 1000.0 * i / fs);   // 0 dBFS, 12 dB ueber der Decke
            const float y = x * ovca::toGain (ovca::step (s, c, std::abs (x), std::abs (x), 0.0f));
            peak = std::max (peak, std::abs (y));
            grMax = std::max (grMax, s.lim);
        }
        check (ovca::toDb (peak) <= -12.0f + 0.01f, "Limiter: Ausgang ueberschreitet die Decke nie", -12.0, ovca::toDb (peak));
        check (near (grMax, 12.0, 0.01), "Limiter: regelt genau den Ueberschuss weg", 12.0, grMax);

        // Unter der Decke bleibt der Limiter untaetig
        s.reset();
        float lim = 0.0f;
        for (int i = 0; i < 4800; ++i)
        {
            const float x = 0.2f * (float) std::sin (2.0 * pi * 1000.0 * i / fs);
            ovca::step (s, c, std::abs (x), std::abs (x), 0.0f);
            lim = std::max (lim, s.lim);
        }
        check (lim == 0.0f, "Limiter: unter der Decke keine Regelung", 0.0, lim);

        // Release: nach 0,1 s auf 37 % zurueck
        s.reset();
        s.lim = 10.0f;
        for (int i = 0; i < 4800; ++i)
            ovca::step (s, c, 0.0f, 0.0f, 0.0f);
        check (near (s.lim / 10.0, 0.368, 0.01), "Limiter: Release 0,1 s", 0.368, s.lim / 10.0);

        // Kompressor mit viel Makeup, Limiter dahinter haelt die Decke trotzdem
        ovca::Coefs both = c;
        both.compIn = true;
        both.thresholdDb = -30.0f;
        both.ratio = 3.0f;
        s.reset();
        peak = 0.0f;
        float compMax = 0.0f;
        for (int i = 0; i < 96000; ++i)
        {
            const float x = 0.5f * (float) std::sin (2.0 * pi * 1000.0 * i / fs);
            const float y = x * ovca::toGain (ovca::step (s, both, std::abs (x), std::abs (x), 20.0f));
            peak = std::max (peak, std::abs (y));
            compMax = std::max (compMax, s.comp);
        }
        check (ovca::toDb (peak) <= -12.0f + 0.01f, "Kompressor + 20 dB Makeup: Limiter haelt die Decke", -12.0, ovca::toDb (peak));
        const float expectedComp = ovca::staticGr (ovca::toDb (0.5f), -30.0f, 3.0f);
        check (near (compMax, expectedComp, 0.2), "Kompressor regelt unabhaengig vom Limiter", expectedComp, compMax);
    }

    void testSwitchOff()
    {
        ovca::Coefs c;
        c.compIn = false;
        c.limIn = false;
        c.setTimes (0.01f, 4.0f, 48000.0);
        ovca::State s;
        s.comp = 20.0f;
        s.lim = 20.0f;
        float g = 1.0f;
        for (int i = 0; i < 96000; ++i)
            g = ovca::step (s, c, 1.0f, 1.0f, 0.0f);
        check (s.comp == 0.0f && s.lim == 0.0f && g == 0.0f, "ausgeschaltet: Regelung klingt exakt auf 0 dB aus", 0.0, g);
        check (ovca::toGain (0.0f) == 1.0f, "0 dB ist exakt Faktor 1", 1.0, ovca::toGain (0.0f));
    }

    void testDistortion()
    {
        // Herstellerangaben des Vorbilds: 0,02 % bei 0 dBu, 0,006 % bei +10 dBu, 0,004 % bei +20 dBu (1 kHz).
        const double fs = 48000.0;
        const struct { float dbu; double limit; } points[] = { { 0.0f, 0.02 }, { 10.0f, 0.006 }, { 20.0f, 0.004 } };
        char name[96];
        for (const auto& p : points)
        {
            const double a = ovca::toGain (p.dbu + ovca::dbuToDbfs);
            std::vector<double> y (48000);
            for (size_t i = 0; i < y.size(); ++i)
                y[i] = (double) ovca::vcaShape ((float) (a * std::sin (2.0 * pi * 1000.0 * (double) i / fs)));
            const double thd = thdPercent (y, 1000.0, fs);
            std::snprintf (name, sizeof name, "Klirrfaktor bei %+.0f dBu hoechstens %.3f %%", (double) p.dbu, p.limit);
            check (thd <= p.limit, name, p.limit, thd);
        }
        check (ovca::vcaShape (0.0f) == 0.0f, "Stellglied: Stille bleibt Stille", 0.0, ovca::vcaShape (0.0f));
        check (std::isfinite (ovca::vcaShape (1.0e30f)), "Stellglied: extreme Werte bleiben endlich", 1.0, std::isfinite (ovca::vcaShape (1.0e30f)) ? 1.0 : 0.0);
    }
}

int main()
{
    testStaticCurve();
    testTimes();
    testAutoRelease();
    testLimiter();
    testSwitchOff();
    testDistortion();
    std::printf ("\n%d Pruefungen, %d fehlgeschlagen\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
