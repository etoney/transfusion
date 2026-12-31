#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "CDUpdate.h"

class TransfusionLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TransfusionLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool hi, bool down) override;
};

// Every button in the window: a pill that is outlined, lit in gold when on, or solid gold
class Pill : public juce::Button
{
public:
    enum Style { outline, solid, plain, round };
    explicit Pill (const juce::String& text, Style s = outline) : juce::Button (text), style (s) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool hi, bool down) override;
    Style style; bool goldText = false, titleFont = false; float size = 12.0f;
};

// One guitar in the list. Click to pick it; click its star to keep it as a favorite.
class GuitarCell : public juce::Button
{
public:
    explicit GuitarCell (const juce::String& name) : juce::Button (name) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool hi, bool down) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { const bool s = onStar (e.getPosition()); if (s != overStar) { overStar = s; repaint(); } }
    std::function<void()> onStarClick;
    bool chosen = false, star = false, dim = false;
private:
    bool onStar (juce::Point<int> p) const { return p.x > getWidth() - 34; }
    bool overStar = false;
};

// Before and After: the same scale on both, with Before traced as a dashed line over After
class Analyzers : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Analyzers (tf::Engine& e) : engine (e) {}
    void paint (juce::Graphics&) override;
    void update();                                   // from the window's timer
    juce::String afterName; bool raw = false;
private:
    static constexpr int kPoints = 140, kOrder = 13;
    using Curve = std::array<float, (size_t) kPoints>;
    void measure (const tf::Tap&, Curve&);
    juce::Path path (const Curve&, juce::Rectangle<float>, bool closed) const;
    tf::Engine& engine; Curve before, after; float top = -40; bool started = false;
    juce::dsp::FFT fft { kOrder }; juce::dsp::WindowingFunction<float> window { (size_t) 1 << kOrder, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> work = std::vector<float> ((size_t) 2 << kOrder);
};

class PresetMenu : public juce::ComboBox             // reports every pick, even the preset that is already showing
{
public:
    std::function<void (int)> onPick;
    void showPopup() override;
};

class PresetDialog : public juce::Component          // message, question or text entry, drawn over the window
{
public:
    PresetDialog (const juce::String& title, const juce::String& message, bool withTextField, const juce::String& initialText, juce::StringArray buttons,
                  std::function<void (int buttonIndex, const juce::String& text)> onClose);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;
    void mouseDown (const juce::MouseEvent&) override {}
private:
    void finish (int index);
    juce::String title, message; juce::TextEditor field; bool hasField;
    juce::OwnedArray<juce::TextButton> buttons; std::function<void (int, const juce::String&)> onClose; juce::Rectangle<int> panel;
};

// Everything in the window, laid out at 1240 x 920; TransfusionEditor scales it to the window's size
class TransfusionPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1240, kH = 920;
    explicit TransfusionPanel (TransfusionProcessor&);
    ~TransfusionPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() { timerCallback(); }                 // for headless tests

private:
    using Attach = juce::AudioProcessorValueTreeState;
    struct Knob { juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::Label label; std::unique_ptr<Attach::SliderAttachment> att; };
    Knob* makeKnob (const juce::String& id, const juce::String& text, const juce::String& tip, bool light = false);
    static void placeKnob (Knob&, juce::Rectangle<int> cell, int dial);
    void timerCallback() override;

    int guitar() const;
    void setGuitar (int);
    void setChoice (const char* id, int index);
    void stepGuitar (int delta);
    bool matchesFilter (int g) const;
    void refreshGuitar();
    void ownIRClicked();
    void chooseOwnIR();

    static constexpr int kUserIdBase = 1001, kDeleteId = 2001, kFolderId = 2002;
    void refreshPresetBox();
    void presetPicked (int id);
    void stepPreset (int delta);
    void promptSave();
    void openPreset();
    void confirmDelete();
    void showDialog (const juce::String& title, const juce::String& message, bool withTextField, const juce::String& initialText, juce::StringArray buttons, std::function<void (int, const juce::String&)> onResult);
    void showMessage (const juce::String& title, const juce::String& text) { showDialog (title, text, false, {}, { "OK" }, {}); }

    TransfusionProcessor& proc;
    TransfusionLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    Knob *quack, *pick, *amount, *size, *ring, *position, *air, *mix, *width, *output;

    PresetMenu presetBox; Pill prevPreset { "<", Pill::plain }, nextPreset { ">", Pill::plain }, saveButton { "SAVE", Pill::plain }, openButton { "OPEN", Pill::plain };
    Pill rawButton { "HEAR RAW", Pill::solid }; std::unique_ptr<Attach::ButtonAttachment> rawAtt;
    juce::Array<juce::File> userFiles; int lastPresetVersion = -1, chosenPreset = 0;
    std::unique_ptr<PresetDialog> dialog; std::unique_ptr<juce::FileChooser> chooser;

    juce::OwnedArray<GuitarCell> cells; juce::OwnedArray<Pill> filters, pickups;
    Pill ownButton { "Load your own IR" }, prevGuitar { "<", Pill::round }, nextGuitar { ">", Pill::round }, starButton { "star", Pill::round };
    juce::String filter { "All" }; uint32_t favorites = 0; int shownGuitar = -1, shownPickup = -1; bool shownRaw = false; juce::String shownOwn;
    juce::Image picture, crest;

    Analyzers analyzers { proc.engine };
    Pill matchButton { "Level match" }; std::unique_ptr<Attach::ButtonAttachment> matchAtt;
    float meterL = 0, meterR = 0;

    cdupdate::Badge updateBadge { "transfusion", JucePlugin_VersionString, "https://castledangermusic.com/vst" };
    juce::TooltipWindow tooltipWindow { this, 500 };

    juce::Rectangle<int> heroArea, guitarArea, analyzerArea, pickupArea, shapeArea, outArea, presetArea, meterArea, cards[3];
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransfusionPanel)
};

class TransfusionEditor : public juce::AudioProcessorEditor
{
public:
    explicit TransfusionEditor (TransfusionProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    TransfusionPanel panel;
private:
    TransfusionProcessor& proc; bool ready = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransfusionEditor)
};
