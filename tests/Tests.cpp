// Signaltests fuer thisismade Orange VCA-1. Laeuft ohne Host: erzeugt Testsignale, schickt sie durch
// den Processor und vergleicht mit den rechnerisch erwarteten Werten.
// Rueckgabewert 0 = alle Pruefungen bestanden.
// Aufruf mit "--snapshot datei.png" speichert stattdessen ein Bild der Oberflaeche.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
    using P = OrangeVcaProcessor;
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok)
            ++failures;
        std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    }

    void setParam (P& p, const char* id, float value)
    {
        auto* param = p.apvts.getParameter (id);
        jassert (param != nullptr);
        param->setValueNotifyingHost (param->convertTo0to1 (value));
    }

    float getParam (P& p, const char* id)
    {
        return p.apvts.getRawParameterValue (id)->load();
    }

    float db (float gain) { return juce::Decibels::gainToDecibels (gain, -200.0f); }
    float amp (float decibels) { return juce::Decibels::decibelsToGain (decibels); }
    /** Spitzenwert eines Sinus mit dem Pegel dbu (0 VU = +4 dBu = -18 dBFS). */
    float dbu (float level) { return amp (level + ovca::dbuToDbfs); }

    juce::AudioBuffer<float> sine (int channels, int samples, double sampleRate, double freq, float peak)
    {
        juce::AudioBuffer<float> b (channels, samples);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < samples; ++i)
                b.setSample (ch, i, peak * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / sampleRate));
        return b;
    }

    /** Verarbeitet den Puffer blockweise an Ort und Stelle. */
    void run (P& p, juce::AudioBuffer<float>& buffer, int blockSize)
    {
        juce::MidiBuffer midi;
        for (int start = 0; start < buffer.getNumSamples(); start += blockSize)
        {
            const int n = juce::jmin (blockSize, buffer.getNumSamples() - start);
            juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, n);
            p.processBlock (view, midi);
        }
    }

    bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)))
                    return false;
        return true;
    }

    float peakOf (const juce::AudioBuffer<float>& b, int ch, int from, int to) { return b.getMagnitude (ch, from, to - from); }

    float maxDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int from, int to)
    {
        float m = 0.0f;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = from; i < to; ++i)
                m = juce::jmax (m, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        return m;
    }

    std::unique_ptr<P> make (double sampleRate, int block, int channels = 2, bool sidechain = false)
    {
        auto p = std::make_unique<P>();
        juce::AudioProcessor::BusesLayout layout;
        const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        layout.inputBuses.add (set);
        layout.inputBuses.add (sidechain ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled());
        layout.outputBuses.add (set);
        const bool ok = p->setBusesLayout (layout);
        jassertquiet (ok);
        p->setRateAndBufferSizeDetails (sampleRate, block);
        p->prepareToPlay (sampleRate, block);
        return p;
    }

    const char* osName[] = { "off", "2x", "4x" };

    // ------------------------------------------------------------------ Tests
    void testSilence()
    {
        for (int os = 0; os < 3; ++os)
        {
            auto p = make (48000.0, 512);
            setParam (*p, P::idOversampling, (float) os);
            setParam (*p, P::idMakeup, 20.0f);
            setParam (*p, P::idLimIn, 1.0f);
            juce::AudioBuffer<float> b (2, 48000);
            b.clear();
            run (*p, b, 512);
            check (b.getMagnitude (0, 48000) == 0.0f, juce::String ("Stille bleibt exakt Stille, Oversampling ") + osName[os]);
        }
    }

    void testBypassExact()
    {
        auto p = make (48000.0, 512);
        setParam (*p, P::idThreshold, -20.0f);
        setParam (*p, P::idRatio, 3.0f);
        setParam (*p, P::idMakeup, 6.0f);
        setParam (*p, P::idLimIn, 1.0f);
        setParam (*p, P::idLimThreshold, 0.0f);
        auto warm = sine (2, 48000, 48000.0, 1000.0, 0.5f);
        run (*p, warm, 512);                          // erst regeln
        setParam (*p, P::idCompIn, 0.0f);              // dann beide Stufen ausschalten
        setParam (*p, P::idLimIn, 0.0f);
        auto settle = sine (2, 96000, 48000.0, 1000.0, 0.5f);
        run (*p, settle, 512);
        const auto ref = sine (2, 48000, 48000.0, 1000.0, 0.5f);
        auto b = ref;
        run (*p, b, 512);
        check (maxDiff (b, ref, 0, b.getNumSamples()) == 0.0f, "Kompressor und Limiter aus: Ausgang bitgenau gleich Eingang");
    }

    void testCalibration()
    {
        // 0 VU = +4 dBu = -18 dBFS; mit Threshold +12 dBu beginnt das Knie erst bei +7 dBu
        auto p = make (48000.0, 512);
        setParam (*p, P::idThreshold, 12.0f);
        auto b = sine (2, 96000, 48000.0, 1000.0, dbu (4.0f));
        run (*p, b, 512);
        const float out = db (peakOf (b, 0, 48000, 96000));
        check (std::abs (out - (-18.0f)) < 0.01f && p->getGainReductionDb (0) == 0.0f,
               juce::String::formatted ("+4 dBu unter dem Knie laeuft unveraendert durch: %.3f dBFS (soll -18.000)", (double) out));
        check (std::abs (p->getInputLevelDb (0) - (-18.0f)) < 0.3f,
               juce::String::formatted ("Pegelanzeige: +4 dBu Sinus zeigt %.2f dBFS (soll -18, also 0 VU)", (double) p->getInputLevelDb (0)));

        setParam (*p, P::idMakeup, 6.0f);
        auto c = sine (2, 96000, 48000.0, 1000.0, dbu (4.0f));
        run (*p, c, 512);
        const float up = db (peakOf (c, 0, 48000, 96000));
        check (std::abs (up - (-12.0f)) < 0.01f, juce::String::formatted ("Makeup +6 dB: %.3f dBFS (soll -12.000)", (double) up));
    }

    void testStaticCurve()
    {
        // Sinus 20 dB ueber dem Threshold: erwartete Regelung 20 * (1 - 1/Ratio)
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int os = 0; os < 3; ++os)
                for (int r = 0; r < ovca::numRatios; ++r)
                {
                    if (os > 0 && sr != 48000.0)
                        continue;
                    auto p = make (sr, 512);
                    setParam (*p, P::idThreshold, -16.0f);
                    setParam (*p, P::idRatio, (float) r);
                    setParam (*p, P::idAttack, 1.0f);
                    setParam (*p, P::idRelease, 0.4f);
                    setParam (*p, P::idOversampling, (float) os);
                    const int n = (int) (sr * 2.0);
                    auto b = sine (2, n, sr, 1000.0, dbu (4.0f));
                    run (*p, b, 512);
                    const float expected = 20.0f * (1.0f - 1.0f / ovca::ratios[r]);
                    const float measured = (-18.0f) - db (peakOf (b, 0, n / 2, n));
                    check (std::abs (measured - expected) < 0.3f && allFinite (b),
                           juce::String::formatted ("Kennlinie %.1f:1 bei %.0f Hz, Oversampling %s: %.2f dB (soll %.2f)",
                                                    (double) ovca::ratios[r], sr, osName[os], (double) measured, (double) expected));
                    if (r == 2 && os == 0)
                        check (std::abs (p->getGainReductionDb (0) - expected) < 0.3f,
                               juce::String::formatted ("Gain-Change-Anzeige bei %.0f Hz: %.2f dB (soll %.2f)", sr, (double) p->getGainReductionDb (0), (double) expected));
                }
    }

    void testAttackRelease()
    {
        // Sprung von leise auf laut: nach der Attack-Zeit sind 63 % der Regelung erreicht
        for (float attackMs : { 1.0f, 10.0f, 90.0f })
        {
            auto p = make (48000.0, 16);
            setParam (*p, P::idThreshold, -16.0f);
            setParam (*p, P::idRatio, 5.0f);
            setParam (*p, P::idAttack, attackMs);
            const int n = (int) std::lround (attackMs * 48.0);
            auto b = sine (2, juce::jmax (16, n - n % 16), 48000.0, 12000.0, dbu (4.0f));
            run (*p, b, 16);
            const float target = 20.0f * (1.0f - 1.0f / 10.0f);
            const float share = p->getGainReductionDb (0) / target;
            check (std::abs (share - 0.632f) < 0.06f,
                   juce::String::formatted ("Attack %.0f ms: %.0f %% der Regelung nach der Zeit (soll 63)", (double) attackMs, (double) share * 100.0));
        }

        // Signal weg: nach Release-Zeit (plus 20 ms Detektor) ist die Regelung auf rund 37 % gefallen
        for (float release : { 0.1f, 1.0f })
        {
            auto p = make (48000.0, 16);
            setParam (*p, P::idThreshold, -16.0f);
            setParam (*p, P::idRatio, 5.0f);
            setParam (*p, P::idAttack, 0.3f);
            setParam (*p, P::idRelease, release);
            auto loud = sine (2, 48000, 48000.0, 1000.0, dbu (4.0f));
            run (*p, loud, 16);
            const float start = p->getGainReductionDb (0);
            juce::AudioBuffer<float> quiet (2, (int) (release * 48000.0f));
            quiet.clear();
            run (*p, quiet, 16);
            const float share = p->getGainReductionDb (0) / start;
            check (share > 0.36f && share < 0.50f,
                   juce::String::formatted ("Release %.1f s: Regelung nach der Zeit bei %.0f %% (soll 37 bis 50)", (double) release, (double) share * 100.0));
        }
    }

    void testAutoRelease()
    {
        // Auto: flache Regelung erholt sich schnell, tiefe langsam
        float remaining[2] = { 0.0f, 0.0f };
        const float thresholds[2] = { 0.0f, -20.0f };
        for (int k = 0; k < 2; ++k)
        {
            auto p = make (48000.0, 64);
            setParam (*p, P::idThreshold, thresholds[k]);
            setParam (*p, P::idRatio, 5.0f);
            setParam (*p, P::idAttack, 0.3f);
            setParam (*p, P::idAutoRelease, 1.0f);
            auto loud = sine (2, 48000, 48000.0, 1000.0, dbu (4.0f));
            run (*p, loud, 64);
            const float start = p->getGainReductionDb (0);
            juce::AudioBuffer<float> quiet (2, 14400);   // 0,3 s
            quiet.clear();
            run (*p, quiet, 64);
            remaining[k] = p->getGainReductionDb (0) / start;
        }
        check (remaining[1] > remaining[0] + 0.2f,
               juce::String::formatted ("Auto-Release: nach 0,3 s flach noch %.0f %%, tief noch %.0f %%", (double) remaining[0] * 100.0, (double) remaining[1] * 100.0));
    }

    void testLimiter()
    {
        // Nur Limiter, Decke +6 dBu = -16 dBFS, Eingang 0 dBFS
        for (int os = 0; os < 3; ++os)
        {
            auto p = make (48000.0, 512);
            setParam (*p, P::idCompIn, 0.0f);
            setParam (*p, P::idLimIn, 1.0f);
            setParam (*p, P::idLimThreshold, 6.0f);
            setParam (*p, P::idOversampling, (float) os);
            auto b = sine (2, 96000, 48000.0, 1000.0, 1.0f);
            run (*p, b, 512);
            const float all = db (peakOf (b, 0, 0, 96000)), settled = db (peakOf (b, 0, 48000, 96000));
            if (os == 0)
                check (all <= -16.0f + 0.01f, juce::String::formatted ("Limiter: Decke -16 dBFS wird nie ueberschritten: %.3f dBFS", (double) all));
            check (std::abs (settled - (-16.0f)) < (os == 0 ? 0.05f : 0.3f) && p->isLimiting (0),
                   juce::String::formatted ("Limiter eingeschwungen, Oversampling %s: %.3f dBFS (soll -16)", osName[os], (double) settled));
        }

        // Unter der Decke arbeitet der Limiter nicht
        {
            auto p = make (48000.0, 512);
            setParam (*p, P::idCompIn, 0.0f);
            setParam (*p, P::idLimIn, 1.0f);
            setParam (*p, P::idLimThreshold, 18.0f);
            const auto ref = sine (2, 48000, 48000.0, 1000.0, dbu (4.0f));
            auto b = ref;
            run (*p, b, 512);
            check (! p->isLimiting (0) && maxDiff (b, ref, 0, 48000) < 1.0e-5f, "Limiter: unter der Decke bleibt das Signal unveraendert");
        }

        // Kompressor mit 20 dB Makeup, Limiter dahinter haelt die Decke
        {
            auto p = make (48000.0, 512);
            setParam (*p, P::idThreshold, -10.0f);
            setParam (*p, P::idRatio, 1.0f);   // 2:1
            setParam (*p, P::idMakeup, 20.0f);
            setParam (*p, P::idLimIn, 1.0f);
            setParam (*p, P::idLimThreshold, 10.0f);
            auto b = sine (2, 96000, 48000.0, 1000.0, dbu (4.0f));
            run (*p, b, 512);
            const float out = db (peakOf (b, 0, 0, 96000));
            check (out <= -12.0f + 0.01f, juce::String::formatted ("Kompressor + 20 dB Makeup: Limiter haelt -12 dBFS: %.3f dBFS", (double) out));
        }
    }

    void testStereoLink()
    {
        // Links laut, rechts leise
        for (int linked = 1; linked >= 0; --linked)
        {
            auto p = make (48000.0, 512);
            setParam (*p, P::idThreshold, -16.0f);
            setParam (*p, P::idRatio, 1.0f);   // 2:1
            setParam (*p, P::idLink, (float) linked);
            juce::AudioBuffer<float> b (2, 96000);
            b.copyFrom (0, 0, sine (1, 96000, 48000.0, 1000.0, dbu (4.0f)), 0, 0, 96000);
            b.copyFrom (1, 0, sine (1, 96000, 48000.0, 700.0, dbu (-30.0f)), 0, 0, 96000);
            run (*p, b, 512);
            const float grL = -18.0f - db (peakOf (b, 0, 48000, 96000));
            const float grR = -52.0f - db (peakOf (b, 1, 48000, 96000));
            if (linked == 1)
                check (std::abs (grL - 10.0f) < 0.3f && std::abs (grR - grL) < 0.05f,
                       juce::String::formatted ("Stereo-Link: beide Kanaele gleich geregelt (L %.2f dB, R %.2f dB)", (double) grL, (double) grR));
            else
                check (std::abs (grL - 10.0f) < 0.3f && std::abs (grR) < 0.05f,
                       juce::String::formatted ("Link aus: nur der laute Kanal wird geregelt (L %.2f dB, R %.2f dB)", (double) grL, (double) grR));
        }
    }

    void testKeyInput()
    {
        // Hauptsignal leise, Key laut: geregelt wird nach dem Key
        auto p = make (48000.0, 512, 2, true);
        setParam (*p, P::idThreshold, -16.0f);
        setParam (*p, P::idRatio, 1.0f);   // 2:1
        setParam (*p, P::idExtSc, 1.0f);
        juce::AudioBuffer<float> b (4, 96000);
        const auto quiet = sine (1, 96000, 48000.0, 1000.0, dbu (-20.0f));
        const auto loud = sine (1, 96000, 48000.0, 300.0, dbu (4.0f));
        for (int ch = 0; ch < 2; ++ch) b.copyFrom (ch, 0, quiet, 0, 0, 96000);
        for (int ch = 2; ch < 4; ++ch) b.copyFrom (ch, 0, loud, 0, 0, 96000);
        run (*p, b, 512);
        const float gr = -42.0f - db (peakOf (b, 0, 48000, 96000));
        check (std::abs (gr - 10.0f) < 0.4f, juce::String::formatted ("Key-Eingang: leises Signal wird um %.2f dB geregelt (soll 10.00)", (double) gr));

        // Key stumm, Hauptsignal laut: keine Regelung
        auto q = make (48000.0, 512, 2, true);
        setParam (*q, P::idThreshold, -16.0f);
        setParam (*q, P::idExtSc, 1.0f);
        juce::AudioBuffer<float> c (4, 48000);
        c.clear();
        for (int ch = 0; ch < 2; ++ch) c.copyFrom (ch, 0, loud, 0, 0, 48000);
        run (*q, c, 512);
        check (q->getGainReductionDb (0) == 0.0f, "Key-Eingang stumm: keine Regelung trotz lautem Signal");
    }

    void testSidechainHpf()
    {
        float gr[2] = { 0.0f, 0.0f };
        for (int k = 0; k < 2; ++k)
        {
            auto p = make (48000.0, 512);
            setParam (*p, P::idThreshold, -16.0f);
            setParam (*p, P::idRatio, 1.0f);   // 2:1
            setParam (*p, P::idScHpf, k == 0 ? 0.0f : 185.0f);
            auto b = sine (2, 96000, 48000.0, 40.0, dbu (4.0f));
            run (*p, b, 512);
            gr[k] = -18.0f - db (peakOf (b, 0, 48000, 96000));
        }
        check (gr[0] > 8.0f && gr[1] < gr[0] - 5.0f,
               juce::String::formatted ("S/C-Hochpass 185 Hz: 40-Hz-Ton wird schwaecher geregelt (%.2f statt %.2f dB)", (double) gr[1], (double) gr[0]));
    }

    void testMix()
    {
        auto p = make (48000.0, 512);
        setParam (*p, P::idThreshold, -20.0f);
        setParam (*p, P::idMakeup, 10.0f);
        setParam (*p, P::idMix, 0.0f);
        auto settle = sine (2, 48000, 48000.0, 1000.0, 0.5f);   // Mix-Regler faehrt in 30 ms auf den Zielwert
        run (*p, settle, 512);
        const auto ref = sine (2, 48000, 48000.0, 1000.0, 0.5f);
        auto b = ref;
        run (*p, b, 512);
        check (maxDiff (b, ref, 0, 48000) == 0.0f, "Mix dry: Ausgang bitgenau gleich Eingang");
    }

    void testBlockSizeIndependence()
    {
        juce::AudioBuffer<float> out[2];
        const int sizes[2] = { 64, 480 };
        for (int k = 0; k < 2; ++k)
        {
            auto p = make (48000.0, sizes[k]);
            setParam (*p, P::idThreshold, -10.0f);
            setParam (*p, P::idAutoRelease, 1.0f);
            setParam (*p, P::idLimIn, 1.0f);
            setParam (*p, P::idLimThreshold, 6.0f);
            out[k] = sine (2, 48000, 48000.0, 220.0, 0.7f);
            run (*p, out[k], sizes[k]);
        }
        const float d = maxDiff (out[0], out[1], 0, 48000);
        check (d < 1.0e-6f, juce::String::formatted ("Ergebnis unabhaengig von der Blockgroesse (Abweichung %.2e)", (double) d));
    }

    void testInvalidInput()
    {
        auto p = make (48000.0, 512);
        setParam (*p, P::idThreshold, -10.0f);
        setParam (*p, P::idLimIn, 1.0f);
        setParam (*p, P::idScHpf, 100.0f);
        auto b = sine (2, 48000, 48000.0, 1000.0, 0.5f);
        b.setSample (0, 100, std::numeric_limits<float>::quiet_NaN());
        b.setSample (1, 200, std::numeric_limits<float>::infinity());
        b.setSample (0, 300, 1.0e30f);
        run (*p, b, 512);
        b.setSample (0, 300, 0.0f);   // der Ausreisser selbst darf gross bleiben, alles andere muss endlich sein
        check (allFinite (b), "NaN, Inf und 1e30 am Eingang: Ausgang bleibt endlich");
        auto after = sine (2, 96000, 48000.0, 1000.0, dbu (4.0f));
        run (*p, after, 512);
        const float gr = -18.0f - db (peakOf (after, 0, 48000, 96000));
        const float expected = ovca::staticGr (-18.0f, -32.0f, 3.0f);
        check (std::abs (gr - expected) < 0.3f, juce::String::formatted ("danach regelt das Plugin wieder normal: %.2f dB (soll %.2f)", (double) gr, (double) expected));
    }

    void testOversamplingLatency()
    {
        for (int os = 0; os < 3; ++os)
        {
            auto p = make (48000.0, 512);
            setParam (*p, P::idOversampling, (float) os);
            setParam (*p, P::idThreshold, 12.0f);
            auto b = sine (2, 48000, 48000.0, 1000.0, dbu (4.0f));
            run (*p, b, 512);
            const float out = db (peakOf (b, 0, 24000, 48000));
            check (std::abs (out - (-18.0f)) < 0.1f && (os == 0 ? p->getLatencySamples() == 0 : p->getLatencySamples() > 0),
                   juce::String::formatted ("Oversampling %s: Pegel %.2f dBFS, Latenz %d Samples gemeldet", osName[os], (double) out, p->getLatencySamples()));
        }
    }

    void testMono()
    {
        auto p = make (48000.0, 512, 1);
        setParam (*p, P::idThreshold, -16.0f);
        setParam (*p, P::idRatio, 1.0f);   // 2:1
        auto b = sine (1, 96000, 48000.0, 1000.0, dbu (4.0f));
        run (*p, b, 512);
        const float gr = -18.0f - db (peakOf (b, 0, 48000, 96000));
        check (std::abs (gr - 10.0f) < 0.3f, juce::String::formatted ("Mono: %.2f dB Regelung (soll 10.00)", (double) gr));
    }

    void testPresetsAndState()
    {
        auto p = make (48000.0, 512);
        bool ok = p->getNumPrograms() == ovcaNumPresets && ovcaNumPresets >= 20;
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->loadPreset (i);
            auto b = sine (2, 24000, 48000.0, 200.0, 0.8f);
            run (*p, b, 512);
            const auto& ps = ovcaPresets[i];
            ok = ok && allFinite (b) && p->getProgramName (i).isNotEmpty()
                    && std::abs (getParam (*p, P::idThreshold) - ps.threshold) < 0.06f
                    && juce::roundToInt (getParam (*p, P::idRatio)) == ps.ratio
                    && std::abs (getParam (*p, P::idAttack) - ps.attackMs) < 0.01f * ps.attackMs + 0.001f
                    && std::abs (getParam (*p, P::idRelease) - ps.releaseSec) < 0.01f * ps.releaseSec
                    && (getParam (*p, P::idLimIn) > 0.5f) == ps.limiter;
            if (ps.limiter && ps.mix >= 100.0f && ps.oversampling == 0)
                ok = ok && db (b.getMagnitude (0, 24000)) <= ps.limThreshold + ovca::dbuToDbfs + 0.01f;
        }
        check (ok, juce::String::formatted ("%d Werkspresets laden korrekt und liefern gueltiges Audio", ovcaNumPresets));

        // Zustand speichern und in einer neuen Instanz wiederherstellen
        p->loadPreset (6);
        setParam (*p, P::idAttack, 42.0f);
        setParam (*p, P::idLink, 0.0f);
        juce::MemoryBlock state;
        p->getStateInformation (state);
        auto q = make (48000.0, 512);
        q->setStateInformation (state.getData(), (int) state.getSize());
        bool same = q->getCurrentProgram() == 6;
        for (auto* id : { P::idThreshold, P::idRatio, P::idMakeup, P::idAttack, P::idRelease, P::idAutoRelease, P::idCompIn, P::idLimIn,
                          P::idLimThreshold, P::idScHpf, P::idMix, P::idOversampling, P::idLink, P::idExtSc, P::idMeterGr, P::idMeterRange })
            same = same && std::abs (getParam (*p, id) - getParam (*q, id)) < 1.0e-4f;
        check (same && std::abs (getParam (*q, P::idAttack) - 42.0f) < 0.01f, "Zustand speichern und laden: alle 16 Parameter und das Preset stimmen");

        // Kaputte Daten duerfen nichts veraendern
        const char junk[] = "kein gueltiger Zustand";
        q->setStateInformation (junk, (int) sizeof junk);
        check (std::abs (getParam (*q, P::idAttack) - 42.0f) < 0.01f, "Ungueltige Zustandsdaten werden ignoriert");

        // A/B
        p->loadPreset (2);
        p->switchAB (1);
        p->loadPreset (8);
        p->switchAB (0);
        const bool a = p->getCurrentProgram() == 2;
        p->switchAB (1);
        check (a && p->getCurrentProgram() == 8, "A/B: beide Einstellungen bleiben getrennt erhalten");
    }

    void testParameterSweepWhileRunning()
    {
        auto p = make (48000.0, 128);
        juce::Random rng (7);
        bool ok = true;
        float peak = 0.0f;
        for (int block = 0; block < 600; ++block)
        {
            for (auto* param : p->getParameters())
                if (rng.nextFloat() < 0.2f)
                    param->setValueNotifyingHost (rng.nextFloat());
            auto b = sine (2, 128, 48000.0, 333.0, 0.9f);
            run (*p, b, 128);
            ok = ok && allFinite (b);
            peak = juce::jmax (peak, b.getMagnitude (0, 128));
        }
        check (ok && peak < 12.0f, juce::String::formatted ("Zufaellige Parameterwechsel im Betrieb: Ausgang gueltig (Spitze %.2f)", (double) peak));
    }

    int saveSnapshot (const juce::String& path)
    {
        P p;
        p.setRateAndBufferSizeDetails (48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        p.loadPreset (2);
        setParam (p, P::idThreshold, -6.0f);
        auto b = sine (2, 48000, 48000.0, 1000.0, 0.4f);
        run (p, b, 512);

        OrangeVcaEditor editorObject (p);
        auto* editor = &editorObject;
        for (int i = 0; i < 40; ++i)   // Zeiger einschwingen lassen
            editor->refreshMeters();
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (path));
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat png;
        const bool ok = out.openedOk() && png.writeImageToStream (image, out);
        std::printf ("%s %s (%d x %d)\n", ok ? "gespeichert:" : "FEHLER:", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
        return ok ? 0 : 1;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc == 3 && juce::String (argv[1]) == "--snapshot")
        return saveSnapshot (argv[2]);

    testSilence();
    testBypassExact();
    testCalibration();
    testStaticCurve();
    testAttackRelease();
    testAutoRelease();
    testLimiter();
    testStereoLink();
    testKeyInput();
    testSidechainHpf();
    testMix();
    testBlockSizeIndependence();
    testInvalidInput();
    testOversamplingLatency();
    testMono();
    testPresetsAndState();
    testParameterSweepWhileRunning();

    std::printf ("\n%d Pruefungen, %d fehlgeschlagen\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
