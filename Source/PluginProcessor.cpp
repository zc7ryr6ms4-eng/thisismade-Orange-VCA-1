#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

namespace
{
    /** Regelbereich mit logarithmischer Teilung (gleiche Abstaende je Faktor). */
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float s, float e, float n) { return s * std::pow (e / s, n); },
                 [] (float s, float e, float v) { return std::log (juce::jlimit (s, e, v) / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout OrangeVcaProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idThreshold, 1 }, "Threshold",
                    NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withLabel ("dBu")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idRatio, 1 }, "Ratio",
                    StringArray { "1.5:1", "2:1", "3:1", "5:1", "7:1", "10:1" }, 2));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idMakeup, 1 }, "Makeup",
                    NormalisableRange<float> (0.0f, 20.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idAttack, 1 }, "Attack",
                    logRange (0.3f, 90.0f), 10.0f,
                    AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " ms"; })
                        .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idRelease, 1 }, "Release",
                    logRange (0.1f, 4.0f), 0.4f,
                    AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " s"; })
                        .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idAutoRelease, 1 }, "Auto Release", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idCompIn, 1 }, "Compressor In", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idLimIn, 1 }, "Limiter In", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idLimThreshold, 1 }, "Limit Threshold",
                    NormalisableRange<float> (0.0f, 18.0f, 0.1f), 18.0f,
                    AudioParameterFloatAttributes().withLabel ("dBu")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idScHpf, 1 }, "S/C HPF",
                    NormalisableRange<float> (0.0f, 185.0f, 1.0f), 0.0f,
                    AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("off") : String (roundToInt (v)) + " Hz"; })
                        .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idMix, 1 }, "Mix",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                    AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idOversampling, 1 }, "Oversampling",
                    StringArray { "Off", "2x", "4x" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idLink, 1 }, "Stereo Link", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idExtSc, 1 }, "External Key", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idMeterGr, 1 }, "Meter Gain Change", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idMeterRange, 1 }, "Meter +14 dB", false));
    return layout;
}

OrangeVcaProcessor::OrangeVcaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "ORANGEVCA1", createLayout())
{
    pThreshold    = apvts.getRawParameterValue (idThreshold);
    pRatio        = apvts.getRawParameterValue (idRatio);
    pMakeup       = apvts.getRawParameterValue (idMakeup);
    pAttack       = apvts.getRawParameterValue (idAttack);
    pRelease      = apvts.getRawParameterValue (idRelease);
    pAutoRelease  = apvts.getRawParameterValue (idAutoRelease);
    pCompIn       = apvts.getRawParameterValue (idCompIn);
    pLimIn        = apvts.getRawParameterValue (idLimIn);
    pLimThreshold = apvts.getRawParameterValue (idLimThreshold);
    pScHpf        = apvts.getRawParameterValue (idScHpf);
    pMix          = apvts.getRawParameterValue (idMix);
    pOversampling = apvts.getRawParameterValue (idOversampling);
    pLink         = apvts.getRawParameterValue (idLink);
    pExtSc        = apvts.getRawParameterValue (idExtSc);

    for (size_t i = 0; i < 2; ++i)
    {
        meterGr[i].store (0.0f);
        meterLevel[i].store (-120.0f);
        meterLimit[i].store (0.0f);
    }
}

bool OrangeVcaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto main = layouts.getMainOutputChannelSet();
    if (main != juce::AudioChannelSet::mono() && main != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != main)
        return false;

    const auto sc = layouts.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void OrangeVcaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseSampleRate = sampleRate;
    maxBlock = juce::jmax (16, samplesPerBlock);
    const int numCh = juce::jlimit (1, 2, getMainBusNumOutputChannels());

    for (int i = 0; i < 2; ++i)
    {
        const size_t order = (size_t) (i + 1);
        osMain[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) numCh, order,
                                 juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        osSide[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) numCh, order,
                                 juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        osMain[(size_t) i]->initProcessing ((size_t) maxBlock);
        osSide[(size_t) i]->initProcessing ((size_t) maxBlock);
    }

    for (int i = 0; i < 3; ++i)
    {
        juce::dsp::ProcessSpec spec { sampleRate * (double) (1 << i), (juce::uint32) (maxBlock << i), (juce::uint32) numCh };
        scFilter[(size_t) i].prepare (spec);
        scFilter[(size_t) i].setType (juce::dsp::StateVariableTPTFilterType::highpass);
        scFilter[(size_t) i].setResonance (0.7071f);
    }

    scBuffer.setSize (numCh, maxBlock);
    makeupSm.reset (sampleRate, 0.03);
    mixSm.reset (sampleRate, 0.03);
    const bool compIn = pCompIn->load() > 0.5f, limIn = pLimIn->load() > 0.5f;
    makeupSm.setCurrentAndTargetValue (compIn ? pMakeup->load() : 0.0f);
    mixSm.setCurrentAndTargetValue (compIn || limIn ? pMix->load() * 0.01f : 1.0f);

    for (auto& d : dyn)
        d.reset();
    vuEnv = { { 0.0f, 0.0f } };
    activeOs = -1;
    updateOversampling (juce::roundToInt (pOversampling->load()));
}

void OrangeVcaProcessor::reset()
{
    for (auto& d : dyn)
        d.reset();
    vuEnv = { { 0.0f, 0.0f } };
    for (auto& f : scFilter)
        f.reset();
    for (size_t i = 0; i < 2; ++i)
    {
        if (osMain[i] != nullptr) osMain[i]->reset();
        if (osSide[i] != nullptr) osSide[i]->reset();
        meterGr[i].store (0.0f, std::memory_order_relaxed);
        meterLevel[i].store (-120.0f, std::memory_order_relaxed);
        meterLimit[i].store (0.0f, std::memory_order_relaxed);
    }
}

void OrangeVcaProcessor::updateOversampling (int index)
{
    index = juce::jlimit (0, 2, index);
    if (index == activeOs)
        return;

    activeOs = index;
    if (index > 0)
    {
        osMain[(size_t) (index - 1)]->reset();
        osSide[(size_t) (index - 1)]->reset();
        setLatencySamples (juce::roundToInt (osMain[(size_t) (index - 1)]->getLatencyInSamples()));
    }
    else
    {
        setLatencySamples (0);
    }
    scFilter[(size_t) index].reset();
}

void OrangeVcaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainBuf = getBusBuffer (buffer, true, 0);
    auto sideBuf = getBusCount (true) > 1 ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();
    const int numCh = juce::jmin (2, mainBuf.getNumChannels(), scBuffer.getNumChannels());
    const int total = mainBuf.getNumSamples();
    if (numCh == 0 || total == 0)
        return;

    updateOversampling (juce::roundToInt (pOversampling->load()));
    const int os = activeOs;
    const int factor = 1 << os;
    const double fs = baseSampleRate * (double) factor;

    // Parameter fuer diesen Block
    const bool compIn = pCompIn->load() > 0.5f;
    const bool limIn = pLimIn->load() > 0.5f;
    const bool active = compIn || limIn;
    const bool linked = pLink->load() > 0.5f || numCh == 1;
    const bool extSc = pExtSc->load() > 0.5f && sideBuf.getNumChannels() > 0;

    ovca::Coefs c;
    c.thresholdDb = pThreshold->load() + ovca::dbuToDbfs;
    c.ratio = ovca::ratios[juce::jlimit (0, ovca::numRatios - 1, juce::roundToInt (pRatio->load()))];
    c.limThresholdDb = pLimThreshold->load() + ovca::dbuToDbfs;
    c.autoRelease = pAutoRelease->load() > 0.5f;
    c.compIn = compIn;
    c.limIn = limIn;
    c.setTimes (pAttack->load() * 0.001f, pRelease->load(), fs);

    const float ceiling = ovca::toGain (c.limThresholdDb);   // Limiter-Decke als Spitzenwert

    const float hpfHz = pScHpf->load();
    const bool hpfOn = hpfHz >= 20.0f;
    auto& hpf = scFilter[(size_t) os];
    if (hpfOn)
        hpf.setCutoffFrequency (hpfHz);

    // Makeup gehoert zum Kompressor; sind beide Stufen aus, ist der Weg bitgenau durchgeschaltet.
    makeupSm.setTargetValue (compIn ? pMakeup->load() : 0.0f);
    mixSm.setTargetValue (active ? pMix->load() * 0.01f : 1.0f);

    // Ungueltige Werte (NaN/Inf) vom Eingang entfernen: sie wuerden sonst die Filter
    // und die Regelung dauerhaft vergiften.
    auto sanitise = [] (juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            auto* d = b.getWritePointer (ch);
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (d[i]))
                    d[i] = 0.0f;
        }
    };
    sanitise (mainBuf);
    if (extSc)
        sanitise (sideBuf);

    // Eingangspegel fuer die Anzeige: Gleichrichtwert mit VU-Traegheit (99 % nach 300 ms),
    // so skaliert, dass ein Sinus seinen Spitzenwert anzeigt.
    {
        const float vuCoef = ovca::coef (0.065f, baseSampleRate);
        for (int ch = 0; ch < numCh; ++ch)
        {
            const auto* d = mainBuf.getReadPointer (ch);
            float env = vuEnv[(size_t) ch];
            for (int i = 0; i < total; ++i)
                env += vuCoef * (juce::jmin (64.0f, std::abs (d[i])) * juce::MathConstants<float>::halfPi - env);
            vuEnv[(size_t) ch] = env;
            meterLevel[(size_t) ch].store (ovca::toDb (env), std::memory_order_relaxed);
        }
        if (numCh == 1)
            meterLevel[1].store (meterLevel[0].load (std::memory_order_relaxed), std::memory_order_relaxed);
    }

    float grPeak[2] = { 0.0f, 0.0f }, limPeak[2] = { 0.0f, 0.0f };

    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);

        // Steuersignal: Key-Eingang oder das Signal selbst
        for (int ch = 0; ch < numCh; ++ch)
        {
            if (extSc)
                scBuffer.copyFrom (ch, 0, sideBuf, juce::jmin (ch, sideBuf.getNumChannels() - 1), start, n);
            else
                scBuffer.copyFrom (ch, 0, mainBuf, ch, start, n);
        }

        juce::dsp::AudioBlock<float> mainBlock (mainBuf.getArrayOfWritePointers(), (size_t) numCh, (size_t) start, (size_t) n);
        juce::dsp::AudioBlock<float> sideBlock (scBuffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) 0, (size_t) n);

        juce::dsp::AudioBlock<float> work = mainBlock;
        juce::dsp::AudioBlock<float> side = sideBlock;
        if (os > 0)
        {
            work = osMain[(size_t) (os - 1)]->processSamplesUp (mainBlock);
            side = osSide[(size_t) (os - 1)]->processSamplesUp (sideBlock);
        }

        const int len = (int) work.getNumSamples();
        for (int i = 0; i < len; ++i)
        {
            float key[2] = { 0.0f, 0.0f }, sig[2] = { 0.0f, 0.0f };
            for (int ch = 0; ch < numCh; ++ch)
            {
                // Detektor-Eingang auf +36 dBFS begrenzen: ein einzelner Ausreisser (z. B. 1e30)
                // wuerde sonst die Regelung sekundenlang zuziehen. Das Audiosignal selbst bleibt unberuehrt.
                float s = juce::jlimit (-64.0f, 64.0f, side.getSample (ch, i));
                if (hpfOn)
                    s = hpf.processSample (ch, s);
                key[ch] = std::abs (s);
                sig[ch] = juce::jmin (64.0f, std::abs (work.getSample (ch, i)));
            }
            if (linked)
            {
                key[0] = key[1] = juce::jmax (key[0], key[1]);
                sig[0] = sig[1] = juce::jmax (sig[0], sig[1]);
            }

            // Makeup und Mix nur einmal pro Eingangs-Sample weiterschalten
            const bool tick = (i % factor) == 0;
            const float makeup = tick ? makeupSm.getNextValue() : makeupSm.getCurrentValue();
            const float mix = tick ? mixSm.getNextValue() : mixSm.getCurrentValue();

            for (int ch = 0; ch < numCh; ++ch)
            {
                auto& state = dyn[(size_t) ch];
                const float gainDb = ovca::step (state, c, key[ch], sig[ch], makeup);
                grPeak[ch] = juce::jmax (grPeak[ch], state.comp + state.lim);
                limPeak[ch] = juce::jmax (limPeak[ch], state.lim);

                const float dry = work.getSample (ch, i);
                float wet = dry * ovca::toGain (gainDb);
                if (active)
                    wet = ovca::vcaShape (wet);
                if (limIn)   // Rundung und Stellglied duerfen die Decke nicht um Bruchteile ueberschreiten
                    wet = juce::jlimit (-ceiling, ceiling, wet);
                work.setSample (ch, i, dry + mix * (wet - dry));
            }
        }

        if (os > 0)
            osMain[(size_t) (os - 1)]->processSamplesDown (mainBlock);
    }

    if (numCh == 1)
    {
        grPeak[1] = grPeak[0];
        limPeak[1] = limPeak[0];
    }
    for (size_t ch = 0; ch < 2; ++ch)
    {
        meterGr[ch].store (grPeak[ch], std::memory_order_relaxed);
        meterLimit[ch].store (limPeak[ch], std::memory_order_relaxed);
    }
}

// ------------------------------------------------------------------ Presets
int OrangeVcaProcessor::getNumPrograms() { return ovcaNumPresets; }

const juce::String OrangeVcaProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, ovcaNumPresets) ? juce::String (ovcaPresets[index].name) : juce::String();
}

void OrangeVcaProcessor::setCurrentProgram (int index)
{
    // Hosts melden beim Laden einer Sitzung oft das aktuelle Programm erneut.
    // Das darf die gespeicherten Einstellungen nicht mit Preset-Werten ueberschreiben.
    if (index != currentProgram)
        loadPreset (index);
}

void OrangeVcaProcessor::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, ovcaNumPresets))
        return;

    currentProgram = index;
    const auto& p = ovcaPresets[index];

    auto set = [this] (const char* id, float value)
    {
        if (auto* param = apvts.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (value));
            param->endChangeGesture();
        }
    };

    undoManager.beginNewTransaction ("Preset");
    set (idThreshold, p.threshold);
    set (idRatio, (float) p.ratio);
    set (idMakeup, p.makeup);
    set (idAttack, p.attackMs);
    set (idRelease, p.releaseSec);
    set (idAutoRelease, p.autoRelease ? 1.0f : 0.0f);
    set (idLimIn, p.limiter ? 1.0f : 0.0f);
    set (idLimThreshold, p.limThreshold);
    set (idScHpf, p.scHpf);
    set (idMix, p.mix);
    set (idOversampling, (float) p.oversampling);
    set (idCompIn, 1.0f);
}

// ------------------------------------------------------------------ Zustand
void OrangeVcaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void OrangeVcaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid() && state.hasType (apvts.state.getType()))
        {
            currentProgram = juce::jlimit (0, ovcaNumPresets - 1, (int) state.getProperty ("program", 0));
            apvts.replaceState (state);
            undoManager.clearUndoHistory();
        }
    }
}

void OrangeVcaProcessor::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot)
        return;

    auto current = apvts.copyState();
    current.setProperty ("program", currentProgram, nullptr);
    slots[(size_t) activeSlot] = current;

    if (slots[(size_t) slot].isValid())
    {
        currentProgram = juce::jlimit (0, ovcaNumPresets - 1, (int) slots[(size_t) slot].getProperty ("program", 0));
        apvts.replaceState (slots[(size_t) slot].createCopy());
        undoManager.clearUndoHistory();
    }
    activeSlot = slot;
}

juce::AudioProcessorEditor* OrangeVcaProcessor::createEditor() { return new OrangeVcaEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OrangeVcaProcessor(); }
