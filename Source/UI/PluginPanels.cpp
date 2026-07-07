#include "PluginPanels.h"

const std::array<ModuleInfo, 12>& getModuleInfos()
{
    static const std::array<ModuleInfo, 12> modules {{
        { "DISTORT",    "distortEnabled",    { "distortDrive", "distortTone", "distortBias", "distortMix" },                    { "DRIVE", "TONE", "DC", "MIX" } },
        { "FILTER",     "filterEnabled",     { "filterCutoff", "filterRes", "filterDrive", "filterMix" },                      { "CUTOFF", "RES", "DRIVE", "MIX" } },
        { "CHORUS",     "chorusEnabled",     { "chorusRate", "chorusDepth", "chorusFeedback", "chorusMix" },                   { "RATE", "DEPTH", "FEEDBACK", "MIX" } },
        { "DELAY",      "delayEnabled",      { "delayTime", "delayFeedback", "delayTone", "delayMix" },                        { "TIME", "FEEDBACK", "TONE", "MIX" } },
        { "REVERB",     "reverbEnabled",     { "reverbSize", "reverbDamp", "reverbWidth", "reverbMix" },                       { "SIZE", "DAMP", "WIDTH", "MIX" } },
        { "COMPRESSOR", "compressorEnabled", { "compressorThreshold", "compressorRatio", "compressorAttack", "compressorMix" }, { "THRESH", "RATIO", "ATTACK", "MIX" } },
        { "EQ",         "eqEnabled",         { "eqLowFreq", "eqLowGain", "eqHighFreq", "eqHighGain" },                         { "LOW FREQ", "LOW GAIN", "HIGH FREQ", "HIGH GAIN" } },
        { "FLANGER",    "flangerEnabled",    { "flangerRate", "flangerDepth", "flangerFeedback", "flangerMix" },               { "RATE", "DEPTH", "FEEDBACK", "MIX" } },
        { "PHASER",     "phaserEnabled",     { "phaserRate", "phaserDepth", "phaserCenter", "phaserMix" },                     { "RATE", "DEPTH", "CENTER", "MIX" } },
        { "CONVOLVE",   "convolveEnabled",   { "convolveLength", "convolveTone", "convolveWidth", "convolveMix" },             { "LENGTH", "TONE", "WIDTH", "MIX" } },
        { "UTILITY",    "utilityEnabled",    { "utilityGain", "utilityPan", "utilityBalance", "utilityMix" },                  { "GAIN", "PAN", "BALANCE", "MIX" } },
        { "BODE",       "bodeEnabled",       { "bodeShift", "bodeFine", "bodeFeedback", "bodeMix" },                           { "SHIFT", "FINE", "FEEDBACK", "MIX" } }
    }};

    return modules;
}

LabeledKnob::LabeledKnob()
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f,
                                juce::MathConstants<float>::pi * 2.78f,
                                true);
    addAndMakeVisible (slider);

    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);
}

void LabeledKnob::attach (juce::AudioProcessorValueTreeState& state,
                          const juce::String& parameterId,
                          const juce::String& text)
{
    attachment.reset();
    label.setText (text, juce::dontSendNotification);
    attachment = std::make_unique<Attachment> (state, parameterId, slider);
}

void LabeledKnob::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromBottom (22));
    slider.setBounds (area.reduced (2));
}

LabeledCombo::LabeledCombo()
{
    label.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (label);
    addAndMakeVisible (combo);
}

void LabeledCombo::attach (juce::AudioProcessorValueTreeState& state,
                           const juce::String& parameterId,
                           const juce::String& text)
{
    attachment.reset();
    combo.clear (juce::dontSendNotification);
    label.setText (text, juce::dontSendNotification);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (parameterId)))
        for (int i = 0; i < choice->choices.size(); ++i)
            combo.addItem (choice->choices[i], i + 1);

    attachment = std::make_unique<Attachment> (state, parameterId, combo);
}

void LabeledCombo::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromTop (22));
    combo.setBounds (area.removeFromTop (40));
}

void FilterCurveComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (O2LookAndFeel::line());
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    auto graph = bounds.reduced (18.0f, 28.0f);
    juce::Path curve;
    curve.startNewSubPath (graph.getX(), graph.getY() + graph.getHeight() * 0.36f);

    const std::array<float, 7> points { 0.42f, 0.32f, 0.45f, 0.43f, 0.66f, 0.49f, 0.72f };
    for (size_t i = 0; i < points.size(); ++i)
    {
        const auto x = graph.getX() + graph.getWidth() * static_cast<float> (i) / static_cast<float> (points.size() - 1);
        const auto y = graph.getY() + graph.getHeight() * points[i];
        curve.lineTo (x, y);
    }

    juce::Path fill = curve;
    fill.lineTo (graph.getRight(), graph.getBottom());
    fill.lineTo (graph.getX(), graph.getBottom());
    fill.closeSubPath();

    g.setColour (juce::Colour (0xff050505).withAlpha (0.88f));
    g.fillPath (fill);
    g.setColour (O2LookAndFeel::ink());
    g.strokePath (curve, juce::PathStrokeType (2.0f));

    g.setColour (juce::Colour (0x55606060));
    for (int i = 1; i < 6; ++i)
    {
        const auto x = graph.getX() + graph.getWidth() * static_cast<float> (i) / 6.0f;
        g.drawVerticalLine (static_cast<int> (x), graph.getY(), graph.getBottom());
    }

    g.setColour (juce::Colours::white);
    for (size_t i = 1; i < points.size() - 1; ++i)
    {
        const auto x = graph.getX() + graph.getWidth() * static_cast<float> (i) / static_cast<float> (points.size() - 1);
        const auto y = graph.getY() + graph.getHeight() * points[i];
        g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f);
        g.setColour (O2LookAndFeel::ink());
        g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 2.0f);
        g.setColour (juce::Colours::white);
    }
}

void LfoShapeComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (O2LookAndFeel::line());
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    auto graph = bounds.reduced (18.0f, 36.0f);
    const std::array<float, 12> values { 0.72f, 0.54f, 0.26f, 0.49f, 0.72f, 0.49f, 0.42f, 0.61f, 0.27f, 0.27f, 0.49f, 0.49f };

    juce::Path path;
    for (size_t i = 0; i < values.size(); ++i)
    {
        const auto x = graph.getX() + graph.getWidth() * static_cast<float> (i) / static_cast<float> (values.size() - 1);
        const auto y = graph.getY() + graph.getHeight() * values[i];

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);

        g.setColour (O2LookAndFeel::ink());
        g.fillRect (juce::Rectangle<float> (x - 4.0f, y - 4.0f, 8.0f, 8.0f));
    }

    g.setColour (O2LookAndFeel::ink());
    g.strokePath (path, juce::PathStrokeType (1.8f));
}

void RackPowerButton::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto area = getLocalBounds().toFloat().withSizeKeepingCentre (20.0f, 20.0f);
    const auto active = getToggleState();
    auto colour = active ? O2LookAndFeel::ink() : juce::Colour (0xffababab);

    if (shouldDrawButtonAsHighlighted)
        colour = colour.withAlpha (0.82f);
    if (shouldDrawButtonAsDown)
        area = area.reduced (1.0f);

    const auto centre = area.getCentre();
    const auto radius = area.getWidth() * 0.38f;

    juce::Path arc;
    arc.addCentredArc (centre.x,
                       centre.y + 1.0f,
                       radius,
                       radius,
                       0.0f,
                       juce::MathConstants<float>::pi * 0.20f,
                       juce::MathConstants<float>::pi * 1.80f,
                       true);

    g.setColour (colour);
    g.strokePath (arc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine (centre.x, area.getY() + 2.0f, centre.x, centre.y + 1.0f, 2.0f);
}

RackEditButton::RackEditButton()
    : juce::Button ("edit")
{
    setTooltip ("Edit");
    setTriggeredOnMouseDown (false);
}

void RackEditButton::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto area = getLocalBounds().toFloat().withSizeKeepingCentre (17.0f, 17.0f);
    if (shouldDrawButtonAsDown)
        area = area.translated (0.5f, 0.5f);

    auto colour = O2LookAndFeel::ink();
    if (shouldDrawButtonAsHighlighted)
        colour = colour.withAlpha (0.72f);

    g.setColour (colour);
    g.drawRoundedRectangle (area.reduced (2.0f), 1.5f, 1.4f);
    g.drawLine (area.getX() + 5.0f,
                area.getBottom() - 5.0f,
                area.getRight() - 3.0f,
                area.getY() + 3.0f,
                1.8f);

    juce::Path tip;
    tip.startNewSubPath (area.getRight() - 4.0f, area.getY() + 2.0f);
    tip.lineTo (area.getRight() - 1.0f, area.getY() + 1.0f);
    tip.lineTo (area.getRight() - 2.0f, area.getY() + 4.0f);
    tip.closeSubPath();
    g.fillPath (tip);
}

RackRow::RackRow (juce::AudioProcessorValueTreeState& state, int indexToUse)
    : index (indexToUse)
{
    const auto& module = getModuleInfos()[static_cast<size_t> (index)];
    addAndMakeVisible (power);
    powerAttachment = std::make_unique<ToggleAttachment> (state, module.enabledId, power);

    addAndMakeVisible (edit);
    edit.onClick = [this]
    {
        if (onSelected)
            onSelected (index);
    };
}

void RackRow::setSelected (bool shouldBeSelected)
{
    selected = shouldBeSelected;
    repaint();
}

void RackRow::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (selected ? juce::Colour (0xfff1f1f0) : juce::Colours::white);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (O2LookAndFeel::line());
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    g.setColour (O2LookAndFeel::ink());
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (getModuleInfos()[static_cast<size_t> (index)].name,
                52, 0, getWidth() - 88, getHeight(), juce::Justification::centredLeft);
}

void RackRow::resized()
{
    auto area = getLocalBounds().reduced (8, 5);
    power.setBounds (area.removeFromLeft (26).withSizeKeepingCentre (24, 24));
    edit.setBounds (area.removeFromRight (26).withSizeKeepingCentre (24, 24));
}

void RackRow::mouseDown (const juce::MouseEvent&)
{
    if (onSelected)
        onSelected (index);
}

RackPanel::RackPanel (juce::AudioProcessorValueTreeState& state)
{
    addButton.onClick = [this]
    {
        if (onAddEffect)
            onAddEffect();
    };
    menuButton.onClick = [this]
    {
        if (onRackMenu)
            onRackMenu();
    };
    dropButton.onClick = [this]
    {
        if (onAddEffect)
            onAddEffect();
    };

    for (auto* button : { &addButton, &menuButton, &dropButton })
        addAndMakeVisible (*button);

    for (int i = 0; i < static_cast<int> (rows.size()); ++i)
    {
        rows[static_cast<size_t> (i)] = std::make_unique<RackRow> (state, i);
        rows[static_cast<size_t> (i)]->onSelected = [this] (int selected)
        {
            setSelectedIndex (selected);
            if (onModuleSelected)
                onModuleSelected (selected);
        };
        addAndMakeVisible (*rows[static_cast<size_t> (i)]);
    }

    setSelectedIndex (1);
}

void RackPanel::setSelectedIndex (int newIndex)
{
    selectedIndex = juce::jlimit (0, static_cast<int> (rows.size()) - 1, newIndex);

    for (int i = 0; i < static_cast<int> (rows.size()); ++i)
        rows[static_cast<size_t> (i)]->setSelected (i == selectedIndex);
}

void RackPanel::paint (juce::Graphics& g)
{
    g.fillAll (O2LookAndFeel::panel());
    g.setColour (O2LookAndFeel::line());
    g.drawRect (getLocalBounds(), 1);

    g.setColour (O2LookAndFeel::ink());
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("EFFECT RACK", 28, 18, 170, 24, juce::Justification::centredLeft);

    const auto rowTop = 58;
    const auto rowGap = 33;

    for (int i = 0; i < static_cast<int> (rows.size()); ++i)
    {
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (juce::String (i + 1).paddedLeft ('0', 2),
                    28,
                    rowTop + 3 + i * rowGap,
                    32,
                    24,
                    juce::Justification::centredLeft);
    }

    const auto footerHeight = 126;
    const auto footerTop = getHeight() - footerHeight - 18;
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("O2 FX", 96, footerTop + 18, 100, 22, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("v1.0.0", 96, footerTop + 42, 100, 20, juce::Justification::centredLeft);
    g.drawText ("C 2026", 96, footerTop + 66, 100, 20, juce::Justification::centredLeft);
    g.drawText ("ALL RIGHTS RESERVED", 96, footerTop + 90, 160, 20, juce::Justification::centredLeft);

    auto logoArea = juce::Rectangle<float> (28.0f, static_cast<float> (footerTop + 22), 56.0f, 70.0f);
    g.setColour (O2LookAndFeel::ink());
    g.drawEllipse (logoArea.withY (logoArea.getY() + 18.0f).withSizeKeepingCentre (42.0f, 42.0f), 6.0f);
    g.drawLine (logoArea.getX() + 10.0f, logoArea.getY() + 15.0f, logoArea.getX() + 42.0f, logoArea.getY() + 47.0f, 6.0f);
    g.fillRect (logoArea.getX(), logoArea.getY(), 28.0f, 6.0f);
    g.fillRect (logoArea.getX(), logoArea.getY(), 6.0f, 28.0f);
}

void RackPanel::resized()
{
    const auto rowX = 68;
    const auto rowW = getWidth() - 88;

    addButton.setBounds (getWidth() - 86, 14, 32, 32);
    menuButton.setBounds (getWidth() - 50, 14, 32, 32);

    for (int i = 0; i < static_cast<int> (rows.size()); ++i)
        rows[static_cast<size_t> (i)]->setBounds (rowX, 58 + i * 33, rowW, 30);

    const auto rowTop = 58;
    const auto rowGap = 33;
    const auto rowHeight = 30;
    const auto rowsBottom = rowTop + static_cast<int> (rows.size() - 1) * rowGap + rowHeight;
    const auto footerTop = getHeight() - 126 - 18;
    const auto dropTop = rowsBottom + 18;
    const auto dropHeight = juce::jlimit (36, 52, footerTop - dropTop - 12);
    dropButton.setBounds (26, dropTop, getWidth() - 52, dropHeight);
}
