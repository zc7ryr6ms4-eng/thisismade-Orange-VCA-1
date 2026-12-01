#include "PluginEditor.h"

namespace
{
    // Aufteilung des Fensters (960 x 700)
    const juce::Rectangle<int> leftPanel  { 14, 70, 480, 572 };
    const juce::Rectangle<int> meterArea  { 508, 70, 438, 200 };
    const juce::Rectangle<int> sidePanel  { 508, 282, 438, 360 };
    const juce::Rectangle<int> bottomBar  { 14, 654, 932, 30 };

    const int knobSize = 60;
    const int knobCentreY = 78;      // Abstand der Knopfmitte von der Zellen-Oberkante
    const float tickInner = 33.0f, tickOuter = 41.0f, markRadius = 53.0f;

    juce::Rectangle<int> gridCell (juce::Rectangle<int> panel, int cols, int rows, int col, int row)
    {
        const int w = panel.getWidth() / cols, h = panel.getHeight() / rows;
        return { panel.getX() + col * w, panel.getY() + row * h, w, h };
    }

    juce::Point<float> polar (juce::Point<float> centre, float radius, float degFromTop)
    {
        const float a = juce::degreesToRadians (degFromTop);
        return { centre.x + radius * std::sin (a), centre.y - radius * std::cos (a) };
    }

    // VU-Skala: Wert in VU -> Position auf dem Bogen (0 = links, 1 = rechts)
    const float vuMarks[]     = { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f };
    const float vuFractions[] = { 0.0f, 0.19f, 0.31f, 0.41f, 0.53f, 0.60f, 0.68f, 0.77f, 0.85f, 0.92f, 1.0f };
    const char* const vuTexts[] = { "20", "10", "7", "5", "3", "2", "1", "0", "1", "2", "3" };
    const int numVuMarks = 11;
    const float vuSweep = 45.0f;
}

juce::Font ovcaSans (float height, bool bold)
{
    return juce::Font (juce::FontOptions().withHeight (height).withStyle (bold ? "Bold" : "Regular"));
}

juce::Font ovcaMono (float height)
{
    return juce::Font (juce::FontOptions().withName (juce::Font::getDefaultMonospacedFontName()).withHeight (height));
}

// ------------------------------------------------------------- LookAndFeel
void OrangeVcaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                             float rotaryStartAngle, float rotaryEndAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (1.0f);
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    g.setColour (juce::Colours::black.withAlpha (0.08f));
    g.fillEllipse (bounds.translated (0.0f, 2.0f));
    g.setColour (pal::button);
    g.fillEllipse (bounds);
    g.setColour (pal::border);
    g.drawEllipse (bounds, 1.0f);
    g.setColour (pal::panelEdge.withAlpha (0.6f));
    g.drawEllipse (bounds.reduced (radius * 0.2f), 1.0f);

    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float deg = juce::radiansToDegrees (angle);
    g.setColour (pal::orange);
    g.drawLine ({ polar (centre, radius * 0.42f, deg), polar (centre, radius * 0.9f, deg) }, 3.0f);
}

void OrangeVcaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    const auto bounds = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool accent = (bool) b.getProperties().getWithDefault ("accent", false);
    const bool pill = (bool) b.getProperties().getWithDefault ("pill", false);
    const bool lit = accent && b.getToggleState();
    const float corner = pill ? bounds.getHeight() * 0.5f : 10.0f;

    g.setColour (lit ? pal::orange : (down ? pal::buttonDown : (highlighted ? pal::button.brighter (0.2f) : pal::button)));
    g.fillRoundedRectangle (bounds, corner);
    g.setColour (lit ? pal::orange : pal::border);
    g.drawRoundedRectangle (bounds, corner, 1.0f);

    if ((bool) b.getProperties().getWithDefault ("led", false))
    {
        g.setColour (b.getToggleState() ? pal::orange : pal::ledOff);
        g.fillRect (bounds.getRight() - 16.0f, bounds.getY() + 9.0f, 7.0f, 7.0f);
    }
}

void OrangeVcaLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool big = (bool) b.getProperties().getWithDefault ("big", false);
    g.setFont (ovcaMono (big ? 15.0f : 11.0f));
    g.setColour (pal::ink.withAlpha (b.isEnabled() ? 1.0f : 0.35f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

// ---------------------------------------------------------------- VU-Meter
float DualVuMeter::fractionFor (float vu)
{
    if (vu <= vuMarks[0])
        return juce::jmax (-0.06f, (vu - vuMarks[0]) * 0.006f);          // Ruhelage knapp links der Skala
    if (vu >= vuMarks[numVuMarks - 1])
        return juce::jmin (1.05f, 1.0f + (vu - vuMarks[numVuMarks - 1]) * 0.05f);
    for (int i = 1; i < numVuMarks; ++i)
        if (vu <= vuMarks[i])
            return juce::jmap (vu, vuMarks[i - 1], vuMarks[i], vuFractions[i - 1], vuFractions[i]);
    return 1.0f;
}

void DualVuMeter::setValues (float vuLeft, float vuRight, bool limitLeft, bool limitRight)
{
    const float v[2] = { vuLeft, vuRight };
    const bool l[2] = { limitLeft, limitRight };
    bool changed = false;
    for (int i = 0; i < 2; ++i)
    {
        if (std::abs (fractionFor (v[i]) - fractionFor (value[i])) > 0.001f || l[i] != limit[i])
            changed = true;
        value[i] = v[i];
        limit[i] = l[i];
    }
    if (changed)
        repaint();
}

void DualVuMeter::paintMeter (juce::Graphics& g, juce::Point<float> pivot, float radius, int ch)
{
    auto degFor = [] (float fraction) { return -vuSweep + fraction * 2.0f * vuSweep; };
    const float zero = degFor (vuFractions[7]);

    juce::Path arc, hot;
    arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, juce::degreesToRadians (-vuSweep), juce::degreesToRadians (zero), true);
    hot.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, juce::degreesToRadians (zero), juce::degreesToRadians (vuSweep), true);
    g.setColour (pal::red);
    g.strokePath (arc, juce::PathStrokeType (1.5f));
    g.strokePath (hot, juce::PathStrokeType (5.0f));

    g.setFont (ovcaMono (11.0f));
    for (int i = 0; i < numVuMarks; ++i)
    {
        const float deg = degFor (vuFractions[i]);
        g.drawLine ({ polar (pivot, radius, deg), polar (pivot, radius + 9.0f, deg) }, 1.5f);
        g.drawText (vuTexts[i], juce::Rectangle<float> (30.0f, 14.0f).withCentre (polar (pivot, radius + 21.0f, deg)),
                    juce::Justification::centred, false);
    }

    g.setFont (ovcaSans (10.0f));
    g.drawText ("VU", juce::Rectangle<float> (40.0f, 14.0f).withCentre ({ pivot.x, pivot.y - radius + 46.0f }), juce::Justification::centred, false);
    g.setFont (ovcaMono (11.0f));
    g.drawText (ch == 0 ? "L" : "R", juce::Rectangle<float> (pivot.x - 97.0f, pivot.y - 3.0f, 20.0f, 14.0f), juce::Justification::centredLeft, false);

    // Limit-Anzeige
    g.setColour (limit[ch] ? pal::orange : juce::Colour (0xff3a2a24));
    g.fillRect (pivot.x + 62.0f, pivot.y - 1.0f, 7.0f, 7.0f);
    g.setColour (pal::red);
    g.setFont (ovcaMono (10.0f));
    g.drawText ("lim", juce::Rectangle<float> (pivot.x + 73.0f, pivot.y - 4.0f, 30.0f, 14.0f), juce::Justification::centredLeft, false);

    // Zeiger
    g.setColour (juce::Colour (0xffff5a4a));
    g.drawLine ({ pivot, polar (pivot, radius + 5.0f, degFor (fractionFor (value[ch]))) }, 2.0f);
    g.setColour (pal::redDim);
    g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre (pivot));
}

void DualVuMeter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (pal::display);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colour (0xff8c8c8f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (juce::Colour (0xff2a2020));
    g.drawLine (b.getCentreX(), 16.0f, b.getCentreX(), b.getBottom() - 16.0f, 1.0f);

    const float radius = 112.0f;
    paintMeter (g, { b.getWidth() * 0.25f + 2.5f, b.getBottom() - 20.0f }, radius, 0);
    paintMeter (g, { b.getWidth() * 0.75f - 2.5f, b.getBottom() - 20.0f }, radius, 1);
}

// ------------------------------------------------------------------ Editor
OrangeVcaEditor::OrangeVcaEditor (OrangeVcaProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    using P = OrangeVcaProcessor;

    // Linkes Feld: drei Spalten, drei Reihen
    addKnob (P::idThreshold, "01  THRESHOLD dBu",
             { { -24, "-24" }, { -18, "" }, { -12, "-12" }, { -6, "" }, { 0, "0" }, { 6, "" }, { 12, "+12" } },
             gridCell (leftPanel, 3, 3, 0, 0));
    addKnob (P::idRatio, "02  RATIO",
             { { 0, "1.5" }, { 1, "2" }, { 2, "3" }, { 3, "5" }, { 4, "7" }, { 5, "10" } },
             gridCell (leftPanel, 3, 3, 1, 0));
    addKnob (P::idMakeup, "03  MAKEUP dB",
             { { 0, "0" }, { 2, "" }, { 4, "" }, { 6, "" }, { 8, "" }, { 10, "10" }, { 12, "" }, { 14, "" }, { 16, "" }, { 18, "" }, { 20, "+20" } },
             gridCell (leftPanel, 3, 3, 2, 0));
    addKnob (P::idAttack, "04  ATTACK ms",
             { { 0.3f, ".3" }, { 1, "1" }, { 3, "3" }, { 10, "10" }, { 30, "30" }, { 90, "90" } },
             gridCell (leftPanel, 3, 3, 0, 1));
    addKnob (P::idRelease, "05  RELEASE s",
             { { 0.1f, ".1" }, { 0.2f, ".2" }, { 0.5f, ".5" }, { 1, "1" }, { 2, "2" }, { 4, "4" } },
             gridCell (leftPanel, 3, 3, 1, 1));
    addKnob (P::idLimThreshold, "09  LIMIT THRESHOLD dBu",
             { { 0, "0" }, { 3, "" }, { 6, "6" }, { 9, "" }, { 12, "12" }, { 15, "" }, { 18, "+18" } },
             gridCell (leftPanel, 3, 3, 2, 2));

    // Rechtes Feld: drei Spalten, zwei Reihen
    addKnob (P::idScHpf, "10  S/C HPF Hz",
             { { 0, "off" }, { 18.5f, "" }, { 37, "" }, { 55.5f, "" }, { 74, "" }, { 92.5f, "" }, { 111, "" }, { 129.5f, "" }, { 148, "" }, { 166.5f, "" }, { 185, "185" } },
             gridCell (sidePanel, 3, 2, 0, 0));
    addKnob (P::idMix, "11  MIX",
             { { 0, "dry" }, { 10, "" }, { 20, "" }, { 30, "" }, { 40, "" }, { 50, "" }, { 60, "" }, { 70, "" }, { 80, "" }, { 90, "" }, { 100, "wet" } },
             gridCell (sidePanel, 3, 2, 1, 0));
    addKnob (P::idOversampling, "12  OVERSAMPLING",
             { { 0, "off" }, { 1, "2x" }, { 2, "4x" } },
             gridCell (sidePanel, 3, 2, 2, 0), 50.0f);

    addAndMakeVisible (meter);

    auto setupToggle = [this] (juce::TextButton& b, const char* paramId, std::unique_ptr<ButtonAttachment>& att)
    {
        b.setClickingTogglesState (true);
        b.onStateChange = [this, &b] { if (b.isDown()) proc.undoManager.beginNewTransaction(); };
        addAndMakeVisible (b);
        att = std::make_unique<ButtonAttachment> (proc.apvts, paramId, b);
    };

    for (auto* b : { &compButton, &limButton })
    {
        b->getProperties().set ("accent", true);
        b->getProperties().set ("big", true);
    }
    compButton.setTitle ("Compressor in");
    limButton.setTitle ("Limiter in");
    setupToggle (compButton, P::idCompIn, compAttachment);
    setupToggle (limButton, P::idLimIn, limAttachment);

    for (auto* b : { &autoButton, &linkButton, &keyButton })
        b->getProperties().set ("led", true);
    setupToggle (autoButton, P::idAutoRelease, autoAttachment);
    setupToggle (linkButton, P::idLink, linkAttachment);
    setupToggle (keyButton, P::idExtSc, keyAttachment);

    for (auto* b : { &grButton, &rangeButton })
    {
        b->getProperties().set ("accent", true);
        b->getProperties().set ("pill", true);
    }
    setupToggle (grButton, P::idMeterGr, grAttachment);
    setupToggle (rangeButton, P::idMeterRange, rangeAttachment);

    for (auto* b : { &undoButton, &redoButton, &aButton, &bButton, &prevButton, &nextButton, &presetButton })
    {
        b->getProperties().set ("pill", true);
        addAndMakeVisible (*b);
    }
    aButton.getProperties().set ("accent", true);
    bButton.getProperties().set ("accent", true);

    undoButton.onClick = [this] { proc.undoManager.undo(); };
    redoButton.onClick = [this] { proc.undoManager.redo(); };
    aButton.onClick = [this] { proc.switchAB (0); };
    bButton.onClick = [this] { proc.switchAB (1); };
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    prevButton.setTitle ("Voriges Preset");
    nextButton.setTitle ("Naechstes Preset");

    setResizable (false, false);
    setSize (editorWidth, editorHeight);
    needle[0] = needleTarget (0);   // Zeiger beim Oeffnen gleich an der richtigen Stelle
    needle[1] = needleTarget (1);
    refreshMeters();
    startTimerHz (30);
}

OrangeVcaEditor::~OrangeVcaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void OrangeVcaEditor::addKnob (const juce::String& paramId, const juce::String& label, std::vector<Tick> ticks,
                               juce::Rectangle<int> cell, float sweepDeg)
{
    auto k = std::make_unique<Knob>();
    k->paramId = paramId;
    k->label = label;
    k->ticks = std::move (ticks);
    k->cell = cell;
    k->sweepDeg = sweepDeg;

    k->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
    const float sweep = juce::degreesToRadians (sweepDeg);
    k->slider->setRotaryParameters (juce::MathConstants<float>::twoPi - sweep, juce::MathConstants<float>::twoPi + sweep, true);
    k->slider->setPopupDisplayEnabled (true, true, this);
    k->slider->setTitle (label.substring (4));
    k->slider->onValueChange = [this, cell] { repaint (cell); };
    k->slider->onDragStart = [this] { proc.undoManager.beginNewTransaction(); };
    addAndMakeVisible (*k->slider);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, *k->slider);

    knobs.push_back (std::move (k));
}

void OrangeVcaEditor::resized()
{
    for (auto& k : knobs)
        k->slider->setBounds (juce::Rectangle<int> (knobSize, knobSize)
                                  .withCentre ({ k->cell.getCentreX(), k->cell.getY() + knobCentreY }));

    meter.setBounds (meterArea);

    auto centred = [] (juce::Rectangle<int> cell, int w, int h)
    {
        return juce::Rectangle<int> (w, h).withCentre ({ cell.getCentreX(), cell.getY() + knobCentreY });
    };

    autoButton.setBounds (centred (gridCell (leftPanel, 3, 3, 2, 1), 136, 52));
    compButton.setBounds (centred (gridCell (leftPanel, 3, 3, 0, 2), 76, 76));
    limButton.setBounds (centred (gridCell (leftPanel, 3, 3, 1, 2), 76, 76));

    linkButton.setBounds (centred (gridCell (sidePanel, 3, 2, 0, 1), 122, 52));
    keyButton.setBounds (centred (gridCell (sidePanel, 3, 2, 1, 1), 122, 52));
    const auto meterCell = gridCell (sidePanel, 3, 2, 2, 1);
    grButton.setBounds (juce::Rectangle<int> (122, 30).withCentre ({ meterCell.getCentreX(), meterCell.getY() + knobCentreY - 19 }));
    rangeButton.setBounds (juce::Rectangle<int> (122, 30).withCentre ({ meterCell.getCentreX(), meterCell.getY() + knobCentreY + 19 }));

    auto bar = bottomBar.reduced (2, 3);
    undoButton.setBounds (bar.removeFromLeft (54));  bar.removeFromLeft (6);
    redoButton.setBounds (bar.removeFromLeft (54));  bar.removeFromLeft (6);
    aButton.setBounds (bar.removeFromLeft (36));     bar.removeFromLeft (6);
    bButton.setBounds (bar.removeFromLeft (36));     bar.removeFromLeft (14);
    prevButton.setBounds (bar.removeFromLeft (36));  bar.removeFromLeft (6);
    nextButton.setBounds (bar.removeFromRight (36)); bar.removeFromRight (6);
    presetButton.setBounds (bar);
}

void OrangeVcaEditor::paintKnobScale (juce::Graphics& g, const Knob& k)
{
    g.setFont (ovcaSans (10.5f));
    g.setColour (pal::label);
    g.drawText (k.label, k.cell.getX() + 10, k.cell.getY() + 8, k.cell.getWidth() - 12, 14, juce::Justification::centredLeft, false);

    const juce::Point<float> centre { (float) k.cell.getCentreX(), (float) (k.cell.getY() + knobCentreY) };
    const double current = k.slider->valueToProportionOfLength (k.slider->getValue());

    g.setFont (ovcaMono (10.5f));
    for (const auto& t : k.ticks)
    {
        const double prop = k.slider->valueToProportionOfLength ((double) t.value);
        const float deg = -k.sweepDeg + (float) prop * 2.0f * k.sweepDeg;
        g.setColour (prop <= current + 1.0e-4 ? pal::orange : pal::tickOff);
        g.drawLine ({ polar (centre, tickInner, deg), polar (centre, tickOuter, deg) }, 1.5f);

        if (t.text[0] != 0)
        {
            g.setColour (pal::ink);
            g.drawText (t.text, juce::Rectangle<float> (40.0f, 14.0f).withCentre (polar (centre, markRadius, deg)),
                        juce::Justification::centred, false);
        }
    }
}

void OrangeVcaEditor::paint (juce::Graphics& g)
{
    g.fillAll (pal::frame);

    // Gehaeuse mit Punktraster
    const auto plate = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (pal::panel);
    g.fillRoundedRectangle (plate, 14.0f);
    g.setColour (pal::dot);
    for (int y = 13; y < getHeight() - 8; y += 16)
        for (int x = 13; x < getWidth() - 8; x += 16)
            g.fillEllipse ((float) x - 1.1f, (float) y - 1.1f, 2.2f, 2.2f);
    g.setColour (pal::panelEdge);
    g.drawRoundedRectangle (plate, 14.0f, 1.2f);

    // Name und Modell
    g.setColour (pal::ink);
    g.setFont (ovcaSans (30.0f));
    g.drawText ("thisismade", 26, 12, 260, 34, juce::Justification::centredLeft, false);
    g.setColour (pal::label);
    g.setFont (ovcaSans (10.5f));
    g.drawText (juce::String::fromUTF8 ("ORANGE VCA-1 / CLASS-A VCA COMPRESSOR \xc2\xb7 LIMITER"), 27, 46, 420, 14, juce::Justification::centredLeft, false);

    const juce::Rectangle<float> badge ((float) getWidth() - 80.0f, 22.0f, 58.0f, 18.0f);
    g.setColour (pal::orange);
    g.drawRoundedRectangle (badge, 9.0f, 1.2f);
    g.setFont (ovcaSans (10.5f));
    g.drawText ("VCA", badge, juce::Justification::centred, false);

    // Bedienfelder
    for (const auto& r : { leftPanel, sidePanel })
    {
        g.setColour (pal::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (pal::line);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }

    for (const auto& k : knobs)
        paintKnobScale (g, *k);

    g.setFont (ovcaSans (10.5f));
    g.setColour (pal::label);
    auto cellLabel = [&g] (juce::Rectangle<int> cell, const char* text)
    {
        g.drawText (text, cell.getX() + 10, cell.getY() + 8, cell.getWidth() - 12, 14, juce::Justification::centredLeft, false);
    };
    cellLabel (gridCell (leftPanel, 3, 3, 2, 1), "06  AUTO RELEASE");
    cellLabel (gridCell (leftPanel, 3, 3, 0, 2), "07  COMPRESSOR");
    cellLabel (gridCell (leftPanel, 3, 3, 1, 2), "08  LIMITER");
    cellLabel (gridCell (sidePanel, 3, 2, 0, 1), "13  STEREO");
    cellLabel (gridCell (sidePanel, 3, 2, 1, 1), "14  SIDECHAIN");
    cellLabel (gridCell (sidePanel, 3, 2, 2, 1), "15  METERS");
}

float OrangeVcaEditor::needleTarget (int ch) const
{
    // "gain change" zeigt die Pegelreduktion von 0 VU abwaerts,
    // sonst den Eingangspegel mit 0 VU = +4 dBu (oder +14 dBu).
    if (grButton.getToggleState())
        return juce::jlimit (-40.0f, 6.0f, -proc.getGainReductionDb (ch));
    const float zeroVuDbfs = (rangeButton.getToggleState() ? 14.0f : 4.0f) + ovca::dbuToDbfs;
    return juce::jlimit (-40.0f, 6.0f, proc.getInputLevelDb (ch) - zeroVuDbfs);
}

void OrangeVcaEditor::refreshMeters()
{
    const bool gainChange = grButton.getToggleState();
    for (int ch = 0; ch < 2; ++ch)
    {
        const float target = needleTarget (ch);
        // Gain Change: schnell in die Regelung, langsamer zurueck. Pegel: Traegheit kommt vom Processor.
        const float rate = gainChange ? (target < needle[ch] ? 0.5f : 0.15f) : 0.6f;
        needle[ch] += rate * (target - needle[ch]);
    }
    meter.setValues (needle[0], needle[1], proc.isLimiting (0), proc.isLimiting (1));

    const auto name = proc.getProgramName (proc.getCurrentProgram());
    if (presetButton.getButtonText() != name)
        presetButton.setButtonText (name);

    aButton.setToggleState (proc.getActiveSlot() == 0, juce::dontSendNotification);
    bButton.setToggleState (proc.getActiveSlot() == 1, juce::dontSendNotification);
    undoButton.setEnabled (proc.undoManager.canUndo());
    redoButton.setEnabled (proc.undoManager.canRedo());
}

void OrangeVcaEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        menu.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram());

    juce::Component::SafePointer<OrangeVcaEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton),
                        [safe] (int result)
                        {
                            if (safe != nullptr && result > 0)
                                safe->proc.loadPreset (result - 1);
                        });
}

void OrangeVcaEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    proc.loadPreset ((proc.getCurrentProgram() + delta + n) % n);
}
