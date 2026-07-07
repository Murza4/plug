#include "PluginEditor.h"

namespace
{
juce::Rectangle<int> removeWithGap (juce::Rectangle<int>& area, int amount, int gap, bool fromLeft)
{
    auto result = fromLeft ? area.removeFromLeft (amount) : area.removeFromRight (amount);

    if (fromLeft)
        area.removeFromLeft (gap);
    else
        area.removeFromRight (gap);

    return result;
}
}

O2FxAudioProcessorEditor::O2FxAudioProcessorEditor (O2FxAudioProcessor& processor)
    : AudioProcessorEditor (&processor),
      audioProcessor (processor),
      rack (processor.parameters)
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (rack);
    rack.onModuleSelected = [this] (int index) { setSelectedModule (index); };
    rack.onAddEffect = [this] { addOrEnableNextEffect(); };
    rack.onRackMenu = [this] { showRackMenu(); };

    addAndMakeVisible (filterCurve);
    addAndMakeVisible (lfoShape);
    addAndMakeVisible (topMix);
    topMix.attach (audioProcessor.parameters, "dryWet", "MIX");

    addAndMakeVisible (filterType);
    filterType.attach (audioProcessor.parameters, "filterType", "FILTER TYPE");
    addAndMakeVisible (moduleMode);

    addAndMakeVisible (modulationAmount);
    modulationAmount.attach (audioProcessor.parameters, "lfo1Amount", "AMOUNT");
    addAndMakeVisible (modulationRate);
    modulationRate.attach (audioProcessor.parameters, "lfo1Rate", "RATE");
    addAndMakeVisible (modulationPhase);
    modulationPhase.attach (audioProcessor.parameters, "lfo1Phase", "PHASE");
    addAndMakeVisible (modulationSmooth);
    modulationSmooth.attach (audioProcessor.parameters, "lfo1Smooth", "SMOOTH");
    addAndMakeVisible (lfoWave);
    lfoWave.attach (audioProcessor.parameters, "lfo1Wave", "WAVE");

    for (auto& knob : moduleKnobs)
    {
        knob = std::make_unique<LabeledKnob>();
        addAndMakeVisible (*knob);
    }

    for (int i = 0; i < static_cast<int> (macroKnobs.size()); ++i)
    {
        macroKnobs[static_cast<size_t> (i)] = std::make_unique<LabeledKnob>();
        macroKnobs[static_cast<size_t> (i)]->attach (audioProcessor.parameters,
                                                     "macro" + juce::String (i + 1),
                                                     "MACRO " + juce::String (i + 1));
        addAndMakeVisible (*macroKnobs[static_cast<size_t> (i)]);
    }

    const std::array<std::pair<const char*, const char*>, 4> globals {{
        { "dryWet", "DRY / WET" },
        { "width", "WIDTH" },
        { "inputGain", "INPUT GAIN" },
        { "outputGain", "OUTPUT GAIN" }
    }};

    for (int i = 0; i < static_cast<int> (globalKnobs.size()); ++i)
    {
        globalKnobs[static_cast<size_t> (i)] = std::make_unique<LabeledKnob>();
        globalKnobs[static_cast<size_t> (i)]->attach (audioProcessor.parameters,
                                                      globals[static_cast<size_t> (i)].first,
                                                      globals[static_cast<size_t> (i)].second);
        addAndMakeVisible (*globalKnobs[static_cast<size_t> (i)]);
    }

    addAndMakeVisible (oversample);
    oversample.attach (audioProcessor.parameters, "oversample", "OVERSAMPLE");
    addAndMakeVisible (quality);
    quality.attach (audioProcessor.parameters, "quality", "QUALITY");

    presetSelector.addItem ("01. INIT - MOTION", 1);
    presetSelector.addItem ("02. VOCAL SPACE", 2);
    presetSelector.addItem ("03. BASS WIDTH", 3);
    presetSelector.setSelectedId (1);
    presetSelector.onChange = [this] { applyPreset (presetSelector.getSelectedId()); };
    addAndMakeVisible (presetSelector);

    modSelector.addItem ("LFO 1", 1);
    modSelector.addItem ("LFO 2", 2);
    modSelector.addItem ("ENV 1", 3);
    modSelector.addItem ("ENV 2", 4);
    modSelector.addItem ("SEQ 1", 5);
    modSelector.addItem ("SEQ 2", 6);
    modSelector.setSelectedId (1);
    modSelector.onChange = [this] { applyModulationView (modSelector.getSelectedId()); };
    addAndMakeVisible (modSelector);

    for (auto* button : { &previousPreset, &nextPreset, &savePreset, &menuButton,
                         &openButton, &playButton, &stopButton, &exportButton })
        addAndMakeVisible (*button);

    for (int i = 0; i < static_cast<int> (modTabs.size()); ++i)
    {
        modTabs[static_cast<size_t> (i)].setClickingTogglesState (true);
        modTabs[static_cast<size_t> (i)].onClick = [this, i]
        {
            for (int tab = 0; tab < static_cast<int> (modTabs.size()); ++tab)
                modTabs[static_cast<size_t> (tab)].setToggleState (tab == i, juce::dontSendNotification);

            modSelector.setSelectedId (i + 1);
            applyModulationView (i + 1);
        };
        addAndMakeVisible (modTabs[static_cast<size_t> (i)]);
    }
    modTabs[0].setToggleState (true, juce::dontSendNotification);

    fileLabel.setJustificationType (juce::Justification::centredLeft);
    fileLabel.setText ("NO FILE", juce::dontSendNotification);
    addAndMakeVisible (fileLabel);
    for (auto* transportButton : { &openButton, &playButton, &stopButton, &exportButton })
        transportButton->setVisible (false);
    fileLabel.setVisible (false);

    configureStandaloneButtons();
    setSelectedModule (1);
    setResizable (false, false);
    setResizeLimits (1536, 900, 1536, 900);
    setSize (1536, 900);
    startTimerHz (12);
}

O2FxAudioProcessorEditor::~O2FxAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void O2FxAudioProcessorEditor::configureStandaloneButtons()
{
    openButton.onClick = [this] { openAudioFile(); };
    playButton.onClick = [this] { audioProcessor.playStandaloneFile(); };
    stopButton.onClick = [this] { audioProcessor.stopStandaloneFile(); };
    exportButton.onClick = [this] { exportAudioFile(); };
    savePreset.onClick = [this] { savePresetToFile(); };
    menuButton.onClick = [this] { showMainMenu(); };
    previousPreset.onClick = [this]
    {
        const auto nextId = presetSelector.getSelectedId() <= 1 ? presetSelector.getNumItems()
                                                                : presetSelector.getSelectedId() - 1;
        presetSelector.setSelectedId (nextId);
    };
    nextPreset.onClick = [this]
    {
        const auto nextId = presetSelector.getSelectedId() >= presetSelector.getNumItems()
                            ? 1
                            : presetSelector.getSelectedId() + 1;
        presetSelector.setSelectedId (nextId);
    };
}

void O2FxAudioProcessorEditor::applyModulationView (int modulationId)
{
    switch (modulationId)
    {
        case 2:
            setParameterValue ("lfo1Wave", 1.0f);
            setParameterValue ("lfo1Rate", 2.4f);
            setParameterValue ("lfo1Amount", 0.18f);
            setParameterValue ("lfo1Smooth", 0.50f);
            break;

        case 3:
            setParameterValue ("lfo1Wave", 3.0f);
            setParameterValue ("lfo1Rate", 0.22f);
            setParameterValue ("lfo1Amount", 0.30f);
            setParameterValue ("lfo1Smooth", 0.72f);
            break;

        case 4:
            setParameterValue ("lfo1Wave", 2.0f);
            setParameterValue ("lfo1Rate", 0.55f);
            setParameterValue ("lfo1Amount", 0.22f);
            setParameterValue ("lfo1Smooth", 0.60f);
            break;

        case 5:
            setParameterValue ("lfo1Wave", 4.0f);
            setParameterValue ("lfo1Rate", 4.0f);
            setParameterValue ("lfo1Amount", 0.26f);
            setParameterValue ("lfo1Smooth", 0.20f);
            break;

        case 6:
            setParameterValue ("lfo1Wave", 2.0f);
            setParameterValue ("lfo1Rate", 7.5f);
            setParameterValue ("lfo1Amount", 0.16f);
            setParameterValue ("lfo1Smooth", 0.08f);
            break;

        default:
            setParameterValue ("lfo1Wave", 0.0f);
            break;
    }
}

void O2FxAudioProcessorEditor::showMainMenu()
{
    juce::PopupMenu menu;
    menu.addItem (20, "Open Audio...");
    menu.addItem (21, "Play");
    menu.addItem (22, "Stop");
    menu.addItem (23, "Export Audio...");
    menu.addSeparator();
    menu.addItem (1, "Select Distort");
    menu.addItem (2, "Select Filter");
    menu.addItem (3, "Select Chorus");
    menu.addItem (4, "Select Delay");
    menu.addItem (5, "Select Reverb");
    menu.addItem (6, "Select Compressor");
    menu.addSeparator();
    menu.addItem (10, "Reset To Init");
    menu.addItem (11, "Save Preset...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuButton),
                        [this] (int result)
                        {
                            if (result >= 1 && result <= 6)
                                setSelectedModule (result - 1);
                            else if (result == 20)
                                openAudioFile();
                            else if (result == 21)
                                audioProcessor.playStandaloneFile();
                            else if (result == 22)
                                audioProcessor.stopStandaloneFile();
                            else if (result == 23)
                                exportAudioFile();
                            else if (result == 10)
                            {
                                presetSelector.setSelectedId (1);
                                applyPreset (1);
                            }
                            else if (result == 11)
                                savePresetToFile();
                        });
}

void O2FxAudioProcessorEditor::showRackMenu()
{
    juce::PopupMenu menu;

    for (int i = 0; i < static_cast<int> (getModuleInfos().size()); ++i)
        menu.addItem (i + 1, getModuleInfos()[static_cast<size_t> (i)].name);

    menu.addSeparator();
    menu.addItem (20, "Enable All Modules");
    menu.addItem (21, "Disable Selected Module");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rack),
                        [this] (int result)
                        {
                            if (result >= 1 && result <= 6)
                                setSelectedModule (result - 1);
                            else if (result == 20)
                                for (const auto& module : getModuleInfos())
                                    setParameterValue (module.enabledId, 1.0f);
                            else if (result == 21)
                                setParameterValue (getModuleInfos()[static_cast<size_t> (selectedModule)].enabledId, 0.0f);
                        });
}

void O2FxAudioProcessorEditor::addOrEnableNextEffect()
{
    for (int i = 0; i < static_cast<int> (getModuleInfos().size()); ++i)
    {
        auto& module = getModuleInfos()[static_cast<size_t> (i)];

        if (auto* value = audioProcessor.parameters.getRawParameterValue (module.enabledId))
        {
            if (value->load() < 0.5f)
            {
                setParameterValue (module.enabledId, 1.0f);
                setSelectedModule (i);
                return;
            }
        }
    }

    setSelectedModule ((selectedModule + 1) % static_cast<int> (getModuleInfos().size()));
}

void O2FxAudioProcessorEditor::savePresetToFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Save O2 FX preset",
                                                       juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                           .getChildFile ("O2FX_Preset.o2fxpreset"),
                                                       "*.o2fxpreset");

    juce::Component::SafePointer<O2FxAudioProcessorEditor> safeThis (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& chooser)
                              {
                                  if (safeThis == nullptr)
                                      return;

                                  auto file = chooser.getResult();
                                  if (file.getFullPathName().isEmpty())
                                      return;

                                  if (! file.hasFileExtension ("o2fxpreset"))
                                      file = file.withFileExtension ("o2fxpreset");

                                  if (auto xml = safeThis->audioProcessor.parameters.copyState().createXml())
                                      xml->writeTo (file);
                              });
}

void O2FxAudioProcessorEditor::setParameterValue (const juce::String& parameterId, float plainValue)
{
    if (auto* parameter = audioProcessor.parameters.getParameter (parameterId))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (plainValue));
        parameter->endChangeGesture();
    }
}

void O2FxAudioProcessorEditor::applyPreset (int presetId)
{
    const auto set = [this] (const juce::String& id, float value) { setParameterValue (id, value); };

    for (const auto& module : getModuleInfos())
        set (module.enabledId, 1.0f);

    switch (presetId)
    {
        case 2:
            set ("dryWet", 0.72f);
            set ("width", 1.28f);
            set ("inputGain", 1.5f);
            set ("outputGain", -1.5f);
            set ("filterType", 1.0f);
            set ("filterCutoff", 6800.0f);
            set ("filterRes", 0.85f);
            set ("filterDrive", 1.2f);
            set ("distortDrive", 4.5f);
            set ("distortTone", 9800.0f);
            set ("distortMix", 0.28f);
            set ("chorusRate", 0.38f);
            set ("chorusDepth", 0.22f);
            set ("chorusFeedback", 0.04f);
            set ("chorusMix", 0.18f);
            set ("delayTime", 185.0f);
            set ("delayFeedback", 0.22f);
            set ("delayMix", 0.16f);
            set ("reverbSize", 0.68f);
            set ("reverbDamp", 0.42f);
            set ("reverbWidth", 0.95f);
            set ("reverbMix", 0.34f);
            set ("compressorThreshold", -22.0f);
            set ("compressorRatio", 3.2f);
            set ("compressorAttack", 5.0f);
            set ("compressorRelease", 145.0f);
            set ("lfo1Rate", 0.42f);
            set ("lfo1Amount", 0.12f);
            setSelectedModule (4);
            break;

        case 3:
            set ("dryWet", 0.88f);
            set ("width", 1.65f);
            set ("inputGain", 2.0f);
            set ("outputGain", -2.0f);
            set ("filterType", 0.0f);
            set ("filterCutoff", 4200.0f);
            set ("filterRes", 1.45f);
            set ("filterDrive", 6.0f);
            set ("distortDrive", 12.0f);
            set ("distortTone", 5200.0f);
            set ("distortBias", 0.04f);
            set ("distortMix", 0.58f);
            set ("chorusRate", 0.72f);
            set ("chorusDepth", 0.52f);
            set ("chorusFeedback", 0.18f);
            set ("chorusMix", 0.36f);
            set ("delayTime", 92.0f);
            set ("delayFeedback", 0.18f);
            set ("delayMix", 0.10f);
            set ("reverbSize", 0.34f);
            set ("reverbDamp", 0.62f);
            set ("reverbWidth", 1.0f);
            set ("reverbMix", 0.12f);
            set ("compressorThreshold", -16.0f);
            set ("compressorRatio", 5.5f);
            set ("compressorAttack", 3.0f);
            set ("compressorRelease", 90.0f);
            set ("lfo1Rate", 0.85f);
            set ("lfo1Amount", 0.20f);
            setSelectedModule (0);
            break;

        default:
            set ("dryWet", 0.82f);
            set ("width", 1.0f);
            set ("inputGain", 0.0f);
            set ("outputGain", 0.0f);
            set ("filterType", 0.0f);
            set ("filterCutoff", 4200.0f);
            set ("filterRes", 1.2f);
            set ("filterDrive", 2.5f);
            set ("distortDrive", 9.0f);
            set ("distortTone", 7500.0f);
            set ("distortBias", 0.0f);
            set ("distortMix", 0.62f);
            set ("chorusRate", 0.7f);
            set ("chorusDepth", 0.45f);
            set ("chorusFeedback", 0.12f);
            set ("chorusMix", 0.35f);
            set ("delayTime", 320.0f);
            set ("delayFeedback", 0.32f);
            set ("delayMix", 0.24f);
            set ("reverbSize", 0.52f);
            set ("reverbDamp", 0.36f);
            set ("reverbWidth", 0.8f);
            set ("reverbMix", 0.22f);
            set ("compressorThreshold", -18.0f);
            set ("compressorRatio", 4.0f);
            set ("compressorAttack", 8.0f);
            set ("compressorRelease", 120.0f);
            set ("lfo1Rate", 1.0f);
            set ("lfo1Amount", 0.25f);
            setSelectedModule (1);
            break;
    }
}

void O2FxAudioProcessorEditor::setSelectedModule (int index)
{
    selectedModule = juce::jlimit (0, static_cast<int> (getModuleInfos().size()) - 1, index);
    rack.setSelectedIndex (selectedModule);

    const auto& module = getModuleInfos()[static_cast<size_t> (selectedModule)];

    for (int i = 0; i < static_cast<int> (moduleKnobs.size()); ++i)
        moduleKnobs[static_cast<size_t> (i)]->attach (audioProcessor.parameters,
                                                      module.paramIds[static_cast<size_t> (i)],
                                                      module.labels[static_cast<size_t> (i)]);

    filterType.setVisible (selectedModule == 1);
    moduleMode.setVisible (false);

    if (selectedModule == 0)
    {
        moduleMode.attach (audioProcessor.parameters, "distortType", "DISTORT TYPE");
        moduleMode.setVisible (true);
    }
    else if (selectedModule == 4)
    {
        moduleMode.attach (audioProcessor.parameters, "reverbMode", "REVERB MODE");
        moduleMode.setVisible (true);
    }
    else if (selectedModule == 9)
    {
        moduleMode.attach (audioProcessor.parameters, "convolveIr", "IR SELECT");
        moduleMode.setVisible (true);
    }
    else if (selectedModule == 11)
    {
        moduleMode.attach (audioProcessor.parameters, "bodeMode", "BODE MODE");
        moduleMode.setVisible (true);
    }
    repaint();
}

void O2FxAudioProcessorEditor::openAudioFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Open an audio file",
                                                       juce::File{},
                                                       "*.wav;*.aif;*.aiff;*.flac;*.mp3");

    juce::Component::SafePointer<O2FxAudioProcessorEditor> safeThis (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& chooser)
                              {
                                  if (safeThis == nullptr)
                                      return;

                                  const auto file = chooser.getResult();
                                  if (file.existsAsFile() && safeThis->audioProcessor.loadStandaloneFile (file))
                                  {
                                      safeThis->fileLabel.setText (safeThis->audioProcessor.getLoadedFileName(),
                                                                   juce::dontSendNotification);
                                      safeThis->audioProcessor.playStandaloneFile();
                                  }
                              });
}

void O2FxAudioProcessorEditor::exportAudioFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Export processed audio",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                                                           .getChildFile ("O2FX_Render.wav"),
                                                       "*.wav");

    juce::Component::SafePointer<O2FxAudioProcessorEditor> safeThis (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& chooser)
                              {
                                  if (safeThis == nullptr)
                                      return;

                                  auto file = chooser.getResult();
                                  if (file.getFullPathName().isEmpty())
                                      return;

                                  if (! file.hasFileExtension ("wav"))
                                      file = file.withFileExtension ("wav");

                                  const auto ok = safeThis->audioProcessor.exportStandaloneFile (file);
                                  safeThis->fileLabel.setText (ok ? "EXPORTED: " + file.getFileName()
                                                                  : "EXPORT FAILED",
                                                               juce::dontSendNotification);
                              });
}

void O2FxAudioProcessorEditor::timerCallback()
{
    if (audioProcessor.hasStandaloneFile())
        fileLabel.setText (audioProcessor.getLoadedFileName(), juce::dontSendNotification);
}

void O2FxAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (O2LookAndFeel::paper());

    auto bounds = getLocalBounds();
    auto top = bounds.removeFromTop (112);
    auto bottom = bounds.removeFromBottom (118);
    auto left = bounds.removeFromLeft (juce::jlimit (280, 310, getWidth() / 5));
    auto right = bounds.removeFromRight (juce::jlimit (280, 320, getWidth() / 5));
    auto center = bounds;

    juce::ignoreUnused (left);

    g.setColour (juce::Colours::white);
    g.fillRect (top);
    g.setColour (O2LookAndFeel::line());
    g.drawHorizontalLine (top.getBottom() - 1, 0.0f, static_cast<float> (getWidth()));

    auto topForLogo = top;
    drawLogo (g, topForLogo.removeFromLeft (330));

    g.setColour (O2LookAndFeel::ink());
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("midi", 1090, 42, 54, 24, juce::Justification::centred);
    g.fillEllipse (1142.0f, 51.0f, 8.0f, 8.0f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("OUTPUT", 1304, 38, 80, 22, juce::Justification::centredLeft);
    g.fillRect (1304, 68, 122, 5);
    g.setColour (juce::Colour (0xffdddddd));
    g.fillRect (1426, 68, 34, 5);

    drawSection (g, center);
    drawSection (g, right);
    drawSection (g, bottom);

    auto centerTop = center.removeFromTop (juce::jlimit (285, 330, juce::roundToInt (center.getHeight() * 0.56f)));
    g.setColour (O2LookAndFeel::ink());
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (juce::String (selectedModule + 1).paddedLeft ('0', 2) + ". "
                    + getModuleInfos()[static_cast<size_t> (selectedModule)].name,
                centerTop.reduced (30, 16).removeFromTop (28),
                juce::Justification::centredLeft);

    auto macroTitle = juce::Rectangle<int> (right.getX() + 28,
                                           right.getY() + 360,
                                           right.getWidth() - 56,
                                           24);
    g.setColour (O2LookAndFeel::ink());
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("MACROS", macroTitle, juce::Justification::centredLeft);

    auto inputArea = bottom.removeFromLeft (360);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("INPUT", inputArea.withTrimmedLeft (132).removeFromTop (44), juce::Justification::bottomLeft);
    g.fillRect (inputArea.getX() + 132, inputArea.getY() + 56, 210, 5);
    g.setColour (juce::Colour (0xffdedede));
    g.fillRect (inputArea.getX() + 342, inputArea.getY() + 56, 34, 5);
    g.setColour (O2LookAndFeel::ink());

    for (int i = 0; i < 40; ++i)
    {
        const int h = 18 + ((i * 17) % 20);
        g.fillRect (inputArea.getX() + 28 + i * 3, inputArea.getBottom() - 54, 1, h);
    }

    g.drawText ("GLOBAL", bottom.withTrimmedLeft (42).removeFromLeft (100), juce::Justification::centredLeft);
}

void O2FxAudioProcessorEditor::drawLogo (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto logo = area.removeFromLeft (110).toFloat().reduced (26.0f, 26.0f);
    g.setColour (O2LookAndFeel::ink());
    g.drawEllipse (logo.withY (logo.getY() + 22.0f).withSizeKeepingCentre (42.0f, 42.0f), 6.0f);
    g.drawLine (logo.getX() + 8.0f, logo.getY() + 10.0f, logo.getX() + 43.0f, logo.getY() + 46.0f, 6.0f);
    g.fillRect (logo.getX(), logo.getY(), 30.0f, 6.0f);
    g.fillRect (logo.getX(), logo.getY(), 6.0f, 30.0f);

    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("O2 FX", area.removeFromTop (58), juce::Justification::bottomLeft);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("ADVANCED MULTI EFFECT", area.removeFromTop (24), juce::Justification::topLeft);
}

void O2FxAudioProcessorEditor::drawSection (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (juce::Colours::white);
    g.fillRect (area);
    g.setColour (O2LookAndFeel::line());
    g.drawRect (area, 1);
}

void O2FxAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    auto top = bounds.removeFromTop (112);
    auto bottom = bounds.removeFromBottom (118);
    auto left = bounds.removeFromLeft (juce::jlimit (280, 310, getWidth() / 5));
    auto right = bounds.removeFromRight (juce::jlimit (280, 320, getWidth() / 5));
    auto center = bounds;

    rack.setBounds (left);

    auto presetGroup = juce::Rectangle<int> (0, 24, juce::jlimit (470, 600, getWidth() - 820), 44);
    presetGroup.setCentre (top.getCentreX(), presetGroup.getCentreY());
    previousPreset.setBounds (presetGroup.removeFromLeft (48));
    presetSelector.setBounds (presetGroup.removeFromLeft (presetGroup.getWidth() - 96));
    nextPreset.setBounds (presetGroup.removeFromLeft (48));
    savePreset.setBounds (presetGroup.translated (12, 0).withWidth (48));

    auto transport = juce::Rectangle<int> (0, 74, 430, 32);
    transport.setCentre (top.getCentreX(), transport.getCentreY());
    openButton.setBounds (removeWithGap (transport, 70, 8, true));
    playButton.setBounds (removeWithGap (transport, 66, 8, true));
    stopButton.setBounds (removeWithGap (transport, 66, 8, true));
    exportButton.setBounds (removeWithGap (transport, 86, 12, true));
    fileLabel.setBounds (transport);

    topMix.setBounds (1188, 14, 92, 88);
    menuButton.setBounds (getWidth() - 72, 36, 44, 44);

    auto rightArea = right.reduced (24, 22);
    modSelector.setBounds (rightArea.removeFromTop (42));
    rightArea.removeFromTop (16);

    auto modRow = rightArea.removeFromTop (104);
    modulationAmount.setBounds (modRow.removeFromLeft (modRow.getWidth() / 2).reduced (12, 2));
    modulationRate.setBounds (modRow.reduced (12, 2));

    rightArea.removeFromTop (8);
    auto phaseRow = rightArea.removeFromTop (88);
    lfoWave.setBounds (phaseRow.removeFromLeft (phaseRow.getWidth() / 2).reduced (8, 8));
    modulationPhase.setBounds (phaseRow.reduced (16, 0));

    rightArea.removeFromTop (4);
    modulationSmooth.setBounds (rightArea.removeFromTop (74).withSizeKeepingCentre (86, 74));

    rightArea.removeFromTop (34);
    auto macroArea = rightArea.reduced (4, 0);
    const auto macroCellH = juce::jmax (54, juce::jmin (68, macroArea.getHeight() / 4));
    for (int i = 0; i < static_cast<int> (macroKnobs.size()); ++i)
    {
        auto cell = macroArea.withTrimmedTop ((i / 2) * macroCellH)
                             .withTrimmedLeft ((i % 2) * (macroArea.getWidth() / 2))
                             .withWidth (macroArea.getWidth() / 2)
                             .withHeight (macroCellH);
        macroKnobs[static_cast<size_t> (i)]->setBounds (cell.reduced (8, 2));
    }

    auto centerTop = center.removeFromTop (juce::jlimit (285, 330, juce::roundToInt (center.getHeight() * 0.56f)));
    centerTop.removeFromTop (58);
    auto editorArea = centerTop.reduced (22, 0);
    auto graphArea = editorArea.removeFromLeft (juce::roundToInt (static_cast<float> (editorArea.getWidth()) * 0.57f));
    auto modeRow = graphArea.removeFromTop (72);
    filterType.setBounds (modeRow.removeFromLeft (168));
    modeRow.removeFromLeft (12);
    moduleMode.setBounds (modeRow.removeFromLeft (174));
    filterCurve.setBounds (graphArea);

    auto knobArea = editorArea.reduced (18, 0);
    for (int i = 0; i < static_cast<int> (moduleKnobs.size()); ++i)
    {
        auto cell = knobArea.withTrimmedTop ((i / 2) * (knobArea.getHeight() / 2))
                            .withTrimmedLeft ((i % 2) * (knobArea.getWidth() / 2))
                            .withWidth (knobArea.getWidth() / 2)
                            .withHeight (knobArea.getHeight() / 2);
        moduleKnobs[static_cast<size_t> (i)]->setBounds (cell.reduced (22, 8));
    }

    auto tabStrip = center.removeFromTop (54);
    auto tabArea = tabStrip.withTrimmedLeft (20).withTrimmedRight (tabStrip.getWidth() - 20 - 540).withTrimmedBottom (8);
    for (int i = 0; i < static_cast<int> (modTabs.size()); ++i)
        modTabs[static_cast<size_t> (i)].setBounds (tabArea.removeFromLeft (90));

    auto lfoArea = center.reduced (20, 12);
    lfoShape.setBounds (lfoArea);

    auto bottomArea = bottom.reduced (24, 16);
    bottomArea.removeFromLeft (390);
    bottomArea.removeFromLeft (102);
    auto globalArea = bottomArea.removeFromLeft (juce::jlimit (560, 620, bottomArea.getWidth() - 330));
    const auto globalCellW = globalArea.getWidth() / static_cast<int> (globalKnobs.size());
    for (int i = 0; i < static_cast<int> (globalKnobs.size()); ++i)
        globalKnobs[static_cast<size_t> (i)]->setBounds (globalArea.removeFromLeft (globalCellW).reduced (12, 0));

    auto qualityArea = bottomArea.reduced (16, 2);
    oversample.setBounds (qualityArea.removeFromLeft (150));
    qualityArea.removeFromLeft (18);
    quality.setBounds (qualityArea.removeFromLeft (150));
}
