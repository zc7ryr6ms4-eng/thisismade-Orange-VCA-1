#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Dynamics.h"

/** thisismade Orange VCA-1 – Class-A-VCA-Kompressor mit nachgeschaltetem Limiter. */
class OrangeVcaProcessor : public juce::AudioProcessor
{
public:
    OrangeVcaProcessor();
    ~OrangeVcaProcessor() override = default;

    // Parameter-IDs
    static constexpr const char* idThreshold = "threshold";
    static constexpr const char* idRatio = "ratio";
    static constexpr const char* idMakeup = "makeup";
    static constexpr const char* idAttack = "attack";
    static constexpr const char* idRelease = "release";
    static constexpr const char* idAutoRelease = "autoRelease";
    static constexpr const char* idCompIn = "compIn";
    static constexpr const char* idLimIn = "limIn";
    static constexpr const char* idLimThreshold = "limThreshold";
    static constexpr const char* idScHpf = "scHpf";
    static constexpr const char* idMix = "mix";
    static constexpr const char* idOversampling = "oversampling";
    static constexpr const char* idLink = "link";
    static constexpr const char* idExtSc = "extSc";
    static constexpr const char* idMeterGr = "meterGr";
    static constexpr const char* idMeterRange = "meterRange";

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "thisismade Orange VCA-1"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    /** Laedt ein Werkspreset, auch wenn es schon gewaehlt ist (setzt Aenderungen zurueck). */
    void loadPreset (int index);
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** A/B-Vergleich: 0 = A, 1 = B. */
    void switchAB (int slot);
    int getActiveSlot() const { return activeSlot; }

    // Anzeigewerte je Kanal (0 = links, 1 = rechts)
    /** Gain Reduction von Kompressor und Limiter zusammen, in dB (positiv). */
    float getGainReductionDb (int ch) const { return meterGr[(size_t) (ch & 1)].load (std::memory_order_relaxed); }
    /** Eingangspegel mit VU-Traegheit, in dBFS (Sinus mit Spitze 1.0 = 0 dBFS). */
    float getInputLevelDb (int ch) const { return meterLevel[(size_t) (ch & 1)].load (std::memory_order_relaxed); }
    /** true, solange der Limiter im letzten Block geregelt hat. */
    bool isLimiting (int ch) const { return meterLimit[(size_t) (ch & 1)].load (std::memory_order_relaxed) > 0.05f; }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateOversampling (int index);

    std::atomic<float>* pThreshold = nullptr;
    std::atomic<float>* pRatio = nullptr;
    std::atomic<float>* pMakeup = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pAutoRelease = nullptr;
    std::atomic<float>* pCompIn = nullptr;
    std::atomic<float>* pLimIn = nullptr;
    std::atomic<float>* pLimThreshold = nullptr;
    std::atomic<float>* pScHpf = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOversampling = nullptr;
    std::atomic<float>* pLink = nullptr;
    std::atomic<float>* pExtSc = nullptr;

    double baseSampleRate = 44100.0;
    int maxBlock = 512;
    int activeOs = -1;

    // Index 0 = 2x, 1 = 4x; je ein Satz fuer Signal und Sidechain (gleiche Laufzeit)
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 2> osMain, osSide;
    // Sidechain-Hochpass je Oversampling-Stufe (off, 2x, 4x)
    std::array<juce::dsp::StateVariableTPTFilter<float>, 3> scFilter;

    juce::AudioBuffer<float> scBuffer;
    juce::SmoothedValue<float> makeupSm, mixSm;

    std::array<ovca::State, 2> dyn;
    std::array<float, 2> vuEnv { { 0.0f, 0.0f } };

    std::array<std::atomic<float>, 2> meterGr, meterLevel, meterLimit;

    int currentProgram = 0;
    int activeSlot = 0;
    std::array<juce::ValueTree, 2> slots;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrangeVcaProcessor)
};
