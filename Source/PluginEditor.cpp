#include "PluginEditor.h"
#include "BinaryData.h"

// Obsidian Black, Warm Charcoal, Slate Graphite, Soft Alabaster, and one accent: Champagne Gold
namespace pal
{
const juce::Colour black { 0xff111113 }, card { 0xff242427 }, inner { 0xff1b1b1e }, line { 0xff3f3f44 }, lifted { 0xff2e2e32 };
const juce::Colour text { 0xfff4f2ee }, soft { 0xffcfcdc9 }, muted { 0xffacaba8 }, gold { 0xffc8a96e }, goldHi { 0xffdcc394 };
}

namespace fnt
{
struct Faces
{
    juce::Typeface::Ptr cinzel = juce::Typeface::createSystemTypefaceFor (BinaryData::CinzelSemiBold_ttf, BinaryData::CinzelSemiBold_ttfSize);
    juce::Typeface::Ptr inter  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
    juce::Typeface::Ptr interB = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
    juce::Typeface::Ptr mono   = juce::Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize);
};
static juce::Font make (juce::Typeface::Ptr f, float points, float tracking) { return juce::Font (juce::FontOptions (f).withPointHeight (points)).withExtraKerningFactor (tracking); }
static const Faces& faces() { static juce::SharedResourcePointer<Faces> f; return *f; }
static juce::Font title (float px, float tracking = 0.06f) { return make (faces().cinzel, px, tracking); }
static juce::Font ui (float px, float tracking = 0.0f)     { return make (faces().inter, px, tracking); }
static juce::Font bold (float px, float tracking = 0.0f)   { return make (faces().interB, px, tracking); }
static juce::Font mono (float px)                          { return make (faces().mono, px, 0.0f); }
}

static void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill, float radius = 12.0f)
{
    g.setColour (fill); g.fillRoundedRectangle (r.toFloat(), radius);
    g.setColour (pal::line); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), radius, 1.0f);
}
static void drawChevron (juce::Graphics& g, juce::Point<float> c, float s, bool left)
{
    juce::Path p; const float d = left ? -1.0f : 1.0f;
    p.startNewSubPath (c.x - d * s * 0.5f, c.y - s); p.lineTo (c.x + d * s * 0.5f, c.y); p.lineTo (c.x - d * s * 0.5f, c.y + s);
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}
static void drawStar (juce::Graphics& g, juce::Point<float> c, float r, bool filled)
{
    juce::Path p; p.addStar (c, 5, r * 0.45f, r);
    if (filled) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.2f));
}

//==============================================================================
TransfusionLookAndFeel::TransfusionLookAndFeel()
{
    using namespace juce;
    setColour (Slider::textBoxTextColourId, pal::muted); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack); setColour (Slider::textBoxHighlightColourId, pal::gold.withAlpha (0.4f));
    setColour (Slider::rotarySliderFillColourId, pal::gold);
    setColour (Label::textColourId, pal::text); setColour (Label::textWhenEditingColourId, pal::text); setColour (Label::backgroundWhenEditingColourId, pal::black); setColour (Label::outlineWhenEditingColourId, pal::gold);
    setColour (ComboBox::textColourId, pal::text); setColour (ComboBox::focusedOutlineColourId, pal::gold);
    setColour (PopupMenu::backgroundColourId, pal::card); setColour (PopupMenu::textColourId, pal::text); setColour (PopupMenu::headerTextColourId, pal::gold);
    setColour (PopupMenu::highlightedBackgroundColourId, pal::gold); setColour (PopupMenu::highlightedTextColourId, pal::black);
    setColour (TextButton::textColourOffId, pal::text); setColour (TextButton::textColourOnId, pal::text);
    setColour (TextEditor::backgroundColourId, pal::black); setColour (TextEditor::textColourId, pal::text); setColour (TextEditor::outlineColourId, pal::line);
    setColour (TextEditor::focusedOutlineColourId, pal::gold); setColour (TextEditor::highlightColourId, pal::gold.withAlpha (0.4f)); setColour (CaretComponent::caretColourId, pal::gold);
    setColour (TooltipWindow::backgroundColourId, pal::lifted); setColour (TooltipWindow::textColourId, pal::text); setColour (TooltipWindow::outlineColourId, pal::line);
}
juce::Font TransfusionLookAndFeel::getComboBoxFont (juce::ComboBox&) { return fnt::bold (14.5f); }
juce::Font TransfusionLookAndFeel::getPopupMenuFont() { return fnt::ui (13.5f); }
juce::Font TransfusionLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return fnt::bold (11.0f, 0.1f); }
void TransfusionLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (pal::inner); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (hi ? pal::gold : pal::line); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
}
void TransfusionLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    juce::Path p; const float x = (float) w - 10.0f, y = (float) h * 0.5f; p.addTriangle (x - 3.6f, y - 2.0f, x + 3.6f, y - 2.0f, x, y + 2.8f);
    g.setColour (b.isMouseOver (true) ? pal::gold : pal::muted); g.fillPath (p);
}
void TransfusionLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (4, 0, box.getWidth() - 22, box.getHeight()); l.setBorderSize ({}); l.setFont (getComboBoxFont (box)); l.setMinimumHorizontalScale (0.75f);
    l.setJustificationType (juce::Justification::centredLeft);
}
juce::Label* TransfusionLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (fnt::mono (s.getProperties()["big"] ? 12.0f : 11.0f)); l->setBorderSize ({}); l->setMinimumHorizontalScale (0.7f);
    return l;
}
juce::Slider::SliderLayout TransfusionLookAndFeel::getSliderLayout (juce::Slider& s)
{
    juce::Slider::SliderLayout l; auto r = s.getLocalBounds();   // dial, a gap for the name, then the value
    l.textBoxBounds = r.removeFromBottom (16); r.removeFromBottom (18); l.sliderBounds = r;
    return l;
}
void TransfusionLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = std::min (b.getWidth(), b.getHeight()), u = size / 48.0f, r = 19.0f * u, thick = 3.4f * u; const auto c = b.getCentre();
    const float angle = a0 + pos * (a1 - a0); const bool over = s.isMouseOverOrDragging() && s.isEnabled();
    const juce::PathStrokeType stroke (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path t; t.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true); g.setColour (pal::line); g.strokePath (t, stroke);
    const auto range = s.getRange(); const bool centred = range.getStart() < 0 && std::abs (range.getStart() + range.getEnd()) < 1.0e-6;
    const float from = centred ? 0.5f * (a0 + a1) : a0;
    if (std::abs (angle - from) > 0.01f) { juce::Path v; v.addCentredArc (c.x, c.y, r, r, 0, std::min (from, angle), std::max (from, angle), true); g.setColour (over ? s.findColour (juce::Slider::rotarySliderFillColourId).brighter (0.25f) : s.findColour (juce::Slider::rotarySliderFillColourId)); g.strokePath (v, stroke); }
    const float br = 14.2f * u; g.setColour (over ? pal::lifted : pal::inner); g.fillEllipse (c.x - br, c.y - br, br * 2, br * 2); g.setColour (pal::line); g.drawEllipse (c.x - br, c.y - br, br * 2, br * 2, 1.0f);
    const auto d = juce::Point<float> (std::sin (angle), -std::cos (angle)); juce::Path hand; hand.startNewSubPath (c + d * (5.0f * u)); hand.lineTo (c + d * (12.0f * u));
    g.setColour (pal::text); g.strokePath (hand, juce::PathStrokeType (2.1f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
void Pill::paintButton (juce::Graphics& g, bool hi, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const float rad = r.getHeight() * 0.5f; const bool on = getToggleState();
    juce::Colour ink = goldText || on ? pal::gold : pal::text;
    if (style == solid)
    {
        g.setColour (on ? pal::lifted : hi ? pal::goldHi : pal::gold); g.fillRoundedRectangle (r, rad); ink = on ? pal::text : pal::black;
        if (on) { g.setColour (pal::text); g.drawRoundedRectangle (r, rad, 1.0f); }
    }
    else if (style != plain)
    {
        if (style == round || hi || down) { g.setColour (hi || down ? pal::lifted : pal::inner); g.fillRoundedRectangle (r, rad); }
        g.setColour (on || hi ? pal::gold : pal::line); g.drawRoundedRectangle (r, rad, 1.0f);
    }
    else if (hi) ink = pal::gold;
    g.setColour (ink.withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    const auto t = getButtonText(); const auto c = r.getCentre();
    if (t == "<" || t == ">") return drawChevron (g, c, style == plain ? 4.6f : 5.6f, t == "<");
    if (t == "star") { g.setColour (pal::gold); return drawStar (g, c, 8.5f, on); }
    g.setFont (titleFont ? fnt::title (size, 0.1f) : fnt::bold (size, style == plain ? 0.1f : 0.0f));
    g.drawFittedText (t, getLocalBounds().reduced (8, 0), juce::Justification::centred, 1, 0.75f);
}

void GuitarCell::paintButton (juce::Graphics& g, bool hi, bool)
{
    if (dim) g.beginTransparencyLayer (0.3f);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (chosen ? pal::lifted : hi ? juce::Colour (0xff222225) : pal::inner); g.fillRoundedRectangle (r, 12.0f);
    g.setColour (chosen ? pal::gold : pal::line); g.drawRoundedRectangle (r, 12.0f, 1.0f);
    g.setColour (pal::text); g.setFont (fnt::bold (13.0f)); g.drawFittedText (getButtonText(), getLocalBounds().withTrimmedLeft (13).withTrimmedRight (star || hi ? 32 : 10), juce::Justification::centredLeft, 2, 0.9f);
    if (star || hi) { g.setColour (star || overStar ? pal::gold : pal::muted); drawStar (g, { (float) getWidth() - 19.0f, (float) getHeight() * 0.5f }, 6.5f, star); }
    if (dim) g.endTransparencyLayer();
}
void GuitarCell::mouseUp (const juce::MouseEvent& e)
{
    if (onStar (e.getPosition()) && onStar (e.getMouseDownPosition()) && getLocalBounds().contains (e.getPosition())) { setState (buttonNormal); if (onStarClick) onStarClick(); return; }
    juce::Button::mouseUp (e);
}

//==============================================================================
void Analyzers::measure (const tf::Tap& tap, Curve& c)
{
    const int n = 1 << kOrder; const float fs = (float) engine.rate();
    std::fill (work.begin(), work.end(), 0.0f); tap.read (work.data(), n);
    window.multiplyWithWindowingTable (work.data(), (size_t) n); fft.performFrequencyOnlyForwardTransform (work.data(), true);
    for (int i = 0; i < kPoints; ++i)
    {
        const float f = 60.0f * std::pow (14000.0f / 60.0f, (float) i / (kPoints - 1)); const int lo = juce::jlimit (1, n / 2 - 1, (int) (f / 1.03f * n / fs)), hi = juce::jlimit (lo + 1, n / 2, (int) std::ceil (f * 1.03f * n / fs));
        float s = 0; for (int k = lo; k < hi; ++k) s += work[(size_t) k] * work[(size_t) k];
        const float d = std::max (-140.0f, 10.0f * std::log10 (s / (float) (hi - lo) + 1.0e-14f) - 20.0f * std::log10 ((float) n * 0.25f) + 4.5f * std::log2 (f / 1000.0f));   // a level mix reads flat
        auto& v = c[(size_t) i]; v = started ? v + (d - v) * (d > v ? 0.5f : 0.12f) : d;
    }
}
void Analyzers::update()
{
    if (engine.rate() <= 0) return;
    measure (engine.before, before); measure (engine.after, after); started = true;
    float peak = -140; for (float v : before) peak = std::max (peak, v); for (float v : after) peak = std::max (peak, v);
    top += (juce::jlimit (-80.0f, 10.0f, peak + 6.0f) - top) * (peak + 6.0f > top ? 0.3f : 0.01f);   // the scale follows your level slowly
    repaint();
}
juce::Path Analyzers::path (const Curve& c, juce::Rectangle<float> r, bool closed) const
{
    juce::Path p; const auto y = [&] (float d) { return r.getY() + 26.0f + juce::jlimit (0.0f, 1.0f, (top - d) / 60.0f) * (r.getHeight() - 26.0f); };
    for (int i = 0; i < kPoints; ++i) { const float x = r.getX() + r.getWidth() * (float) i / (kPoints - 1); if (i == 0) p.startNewSubPath (x, y (c[0])); else p.lineTo (x, y (c[(size_t) i])); }
    if (closed) { p.lineTo (r.getBottomRight()); p.lineTo (r.getBottomLeft()); p.closeSubPath(); }
    return p;
}
void Analyzers::paint (juce::Graphics& g)
{
    auto all = getLocalBounds().toFloat(); const float w = (all.getWidth() - 10.0f) * 0.5f;
    for (int k = 0; k < 2; ++k)
    {
        const auto box = k == 0 ? all.withWidth (w) : all.withLeft (all.getRight() - w); const auto r = box.reduced (1.0f); const auto col = k == 0 ? pal::soft : pal::gold;
        g.setColour (pal::black); g.fillRoundedRectangle (box, 10.0f);
        juce::Path clip; clip.addRoundedRectangle (r, 9.0f);
        {
            juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (clip);
            g.setColour (juce::Colour (0xff2a2a2e)); for (float f : { 0.3f, 0.57f }) g.fillRect (r.getX(), r.getY() + r.getHeight() * f, r.getWidth(), 1.0f);
            g.setFont (fnt::mono (10.5f));
            for (auto [hz, name] : { std::pair<float, const char*> { 100, "100" }, { 1000, "1k" }, { 5000, "5k" } })
            {
                const float x = r.getX() + r.getWidth() * std::log (hz / 60.0f) / std::log (14000.0f / 60.0f);
                g.setColour (juce::Colour (0xff2a2a2e)); g.fillRect (x, r.getY(), 1.0f, r.getHeight()); g.setColour (pal::muted); g.drawText (name, juce::Rectangle<float> (x + 5, r.getBottom() - 19, 40, 14), juce::Justification::centredLeft, false);
            }
            if (started)
            {
                const auto& c = k == 0 ? before : after;
                g.setColour (col.withAlpha (k == 0 ? 0.12f : 0.2f)); g.fillPath (path (c, r, true));
                if (k == 1) { juce::Path dash; const float d[] = { 3.0f, 3.0f }; juce::PathStrokeType (1.0f).createDashedStroke (dash, path (before, r, false), d, 2); g.setColour (juce::Colour (0xff86858a)); g.fillPath (dash); }
                g.setColour (col); g.strokePath (path (c, r, false), juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
            }
        }
        g.setColour (pal::line); g.drawRoundedRectangle (box.reduced (0.5f), 10.0f, 1.0f);
        auto head = r.reduced (12, 9).withHeight (16); g.setColour (col); g.setFont (fnt::bold (11.0f, 0.12f)); g.drawText (k == 0 ? "BEFORE" : "AFTER", head, juce::Justification::centredLeft, false);
        g.setColour (pal::muted); g.setFont (fnt::ui (12.0f)); g.drawText (k == 0 ? "Raw pickup" : raw ? "Bypassed" : afterName, head.withTrimmedLeft (70), juce::Justification::centredRight, true);
    }
}

//==============================================================================
TransfusionPanel::TransfusionPanel (TransfusionProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    crest = juce::ImageCache::getFromMemory (BinaryData::guitar12_jpg, BinaryData::guitar12_jpgSize);
    favorites = TransfusionProcessor::loadFavorites();

    quack    = makeKnob ("quack", "QUACK", "Calms the hard, quacky snap of a piezo pickup. It works harder when you play harder, and leaves soft notes alone.");
    pick     = makeKnob ("pick", "PICK", "Softens the click at the front of each note.");
    amount   = makeKnob ("amount", "AMOUNT", "How much of the guitar's body you hear. 0% is only the corrected pickup.");
    size     = makeKnob ("size", "SIZE", "Makes the guitar bigger and deeper (right) or smaller and tighter (left).");
    ring     = makeKnob ("ring", "RING", "How long the wood keeps ringing. Lower is dry and tight, higher is open and resonant.");
    position = makeKnob ("position", "POSITION", "Moves the mic. Left is over the soundhole: deeper and boomier. Right is up by the neck: leaner and clearer.");
    air      = makeKnob ("air", "AIR", "Adds or removes sparkle at the very top.");
    mix      = makeKnob ("mix", "MIX", "How much room you hear around the guitar.");
    width    = makeKnob ("width", "WIDTH", "Spreads the guitar and the room across the speakers. Folds back to mono cleanly.");
    output   = makeKnob ("outDb", "", "Output level.", true);

    // presets
    presetBox.onPick = [this] (int id) { presetPicked (id); }; presetBox.onChange = [this] { presetPicked (presetBox.getSelectedId()); };
    presetBox.setTooltip ("Presets change the whole sound. Your Pickup and Output settings stay as they are.");
    prevPreset.onClick = [this] { stepPreset (-1); }; nextPreset.onClick = [this] { stepPreset (1); }; saveButton.onClick = [this] { promptSave(); }; openButton.onClick = [this] { openPreset(); };
    prevPreset.setTitle ("Previous preset"); nextPreset.setTitle ("Next preset"); saveButton.setTooltip ("Save these settings as your own preset"); openButton.setTooltip ("Open a preset file, such as one somebody shared with you");
    saveButton.size = openButton.size = 11.0f;
    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevPreset, &nextPreset, &saveButton, &openButton, &rawButton, &ownButton, &prevGuitar, &nextGuitar, &starButton, &analyzers, &matchButton }) addAndMakeVisible (c);
    rawButton.titleFont = true; rawButton.size = 14.0f; rawButton.setClickingTogglesState (true); rawButton.setTooltip ("Compare with the untreated pickup"); rawAtt = std::make_unique<Attach::ButtonAttachment> (proc.apvts, "raw", rawButton);
    matchButton.setClickingTogglesState (true); matchButton.setTooltip ("Keeps the sound as loud as your raw track, so you judge the tone and not the volume. It fine-tunes itself while you play."); matchAtt = std::make_unique<Attach::ButtonAttachment> (proc.apvts, "match", matchButton);

    // guitars
    for (int i = 0; i < tf::kNumBodies; ++i)
    {
        auto* c = cells.add (new GuitarCell (tf::bodies()[(size_t) i].name)); addAndMakeVisible (c);
        c->setTooltip (juce::String (tf::bodies()[(size_t) i].tone) + ". " + tf::bodies()[(size_t) i].note);
        c->onClick = [this, i] { setGuitar (i); }; c->onStarClick = [this, i] { favorites ^= 1u << i; TransfusionProcessor::saveFavorites (favorites); refreshGuitar(); };
    }
    for (auto* t : { "All", "Balanced", "Bright", "Warm", "Woody", "Dark", "Favorites" })
    {
        auto* f = filters.add (new Pill (t)); addAndMakeVisible (f); const juce::String name (t);
        f->onClick = [this, name] { filter = name; refreshGuitar(); };
    }
    ownButton.goldText = true; ownButton.onClick = [this] { ownIRClicked(); }; ownButton.setTooltip ("Use an impulse response file (WAV, AIFF or FLAC) in place of the modeled guitars. It's saved inside your song.");
    prevGuitar.onClick = [this] { stepGuitar (-1); }; nextGuitar.onClick = [this] { stepGuitar (1); }; prevGuitar.setTitle ("Previous guitar"); nextGuitar.setTitle ("Next guitar");
    starButton.setTitle ("Favorite this guitar"); starButton.setTooltip ("Keep this guitar as a favorite"); starButton.onClick = [this] { const int g = guitar(); if (g < tf::kNumBodies) { favorites ^= 1u << g; TransfusionProcessor::saveFavorites (favorites); refreshGuitar(); } };
    for (int i = 0; i < (int) tf::pickups().size(); ++i) { auto* b = pickups.add (new Pill (tf::pickups()[(size_t) i].name)); addAndMakeVisible (b); b->onClick = [this, i] { setChoice ("pickup", i); }; }
    pickups[0]->setTooltip ("A piezo strip under the bridge saddle, the most common kind"); pickups[1]->setTooltip ("A sensor stuck to the soundboard or bridge plate"); pickups[2]->setTooltip ("A magnetic pickup clamped in the soundhole");
    analyzers.setTooltip ("Left: what your pickup sends. Right: what Transfusion makes of it, with the original as a dashed line.");

    updateBadge.setFont (fnt::bold (10.5f)); addChildComponent (updateBadge);
    setSize (kW, kH); refreshPresetBox(); refreshGuitar(); startTimerHz (30);
}
TransfusionPanel::~TransfusionPanel() { stopTimer(); setLookAndFeel (nullptr); }

TransfusionPanel::Knob* TransfusionPanel::makeKnob (const juce::String& id, const juce::String& text, const juce::String& tip, bool light)
{
    auto k = std::make_unique<Knob>();
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    if (light) { k->slider.setColour (juce::Slider::rotarySliderFillColourId, pal::text); k->slider.setColour (juce::Slider::textBoxTextColourId, pal::text); k->slider.getProperties().set ("big", true); }
    k->slider.setMouseDragSensitivity (220);
    k->label.setText (text, juce::dontSendNotification); k->label.setJustificationType (juce::Justification::centred); k->label.setFont (fnt::bold (11.0f, 0.05f)); k->label.setBorderSize ({}); k->label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k->slider); addAndMakeVisible (k->label); k->slider.lookAndFeelChanged();
    k->att = std::make_unique<Attach::SliderAttachment> (proc.apvts, id, k->slider);
    k->slider.setTooltip (tip); k->slider.setTitle (text.isEmpty() ? "Output" : text); k->slider.setComponentID (id);
    if (auto* prm = proc.apvts.getParameter (id)) k->slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    knobs.push_back (std::move (k)); return knobs.back().get();
}
void TransfusionPanel::placeKnob (Knob& k, juce::Rectangle<int> cell, int dial)
{
    const auto r = cell.withSizeKeepingCentre (std::min (cell.getWidth(), dial + 26), dial + 34);
    k.slider.setBounds (r); k.label.setBounds (r.getX() - 6, r.getY() + dial + 1, r.getWidth() + 12, 17);
}

void TransfusionPanel::resized()
{
    heroArea = { 24, 118, 388, 472 }; guitarArea = { 428, 118, 788, 240 }; analyzerArea = { 428, 374, 788, 216 };
    pickupArea = { 24, 606, 388, 292 }; shapeArea = { 428, 606, 572, 292 }; outArea = { 1016, 606, 200, 292 }; presetArea = { 418, 39, 376, 46 };
    // header
    auto p = presetArea.reduced (12, 1); prevPreset.setBounds (p.removeFromLeft (28)); presetBox.setBounds (p.removeFromLeft (168)); nextPreset.setBounds (p.removeFromLeft (28)); p.removeFromLeft (12);
    saveButton.setBounds (p.removeFromLeft (p.getWidth() / 2)); openButton.setBounds (p);
    rawButton.setBounds (806, 39, 158, 46); updateBadge.setBounds (1066, 90, 150, 20);
    // picture
    auto bar = heroArea.withTop (heroArea.getBottom() - 84).reduced (12, 20); prevGuitar.setBounds (bar.removeFromLeft (44)); nextGuitar.setBounds (bar.removeFromRight (44)); starButton.setBounds (heroArea.getX() + 12, heroArea.getY() + 12, 44, 44);
    // guitars
    auto g = guitarArea.reduced (22, 0).withTrimmedTop (16).withTrimmedBottom (18); auto row = g.removeFromTop (32); ownButton.setBounds (row.removeFromRight (132)); row.removeFromRight (12);
    const int widths[] = { 42, 80, 62, 60, 68, 54, 84 }; int total = 0; for (int w : widths) total += w + 6; row.removeFromLeft (row.getWidth() - total + 6);
    for (int i = 0; i < filters.size(); ++i) { filters[i]->setBounds (row.removeFromLeft (widths[i])); row.removeFromLeft (6); }
    g.removeFromTop (12); const float cw = (float) (g.getWidth() - 24) / 4, ch = (float) (g.getHeight() - 16) / 3;
    for (int i = 0; i < cells.size(); ++i) cells[i]->setBounds (juce::Rectangle<float> ((float) g.getX() + (float) (i % 4) * (cw + 8), (float) g.getY() + (float) (i / 4) * (ch + 8), cw, ch).toNearestInt());
    analyzers.setBounds (analyzerArea.reduced (14));
    // pickup
    auto pk = pickupArea.reduced (20, 0).withTrimmedTop (54); auto pr = pk.removeFromTop (32); const int pw = (pr.getWidth() - 12) / 3; for (auto* b : pickups) { b->setBounds (pr.removeFromLeft (pw)); pr.removeFromLeft (6); }
    pk.removeFromBottom (56); placeKnob (*quack, pk.removeFromLeft (pk.getWidth() / 2), 76); placeKnob (*pick, pk, 76);
    // shape
    auto sh = shapeArea.reduced (22, 0).withTrimmedTop (54).withTrimmedBottom (18); cards[0] = sh.removeFromLeft (216); sh.removeFromLeft (10); cards[1] = sh.removeFromLeft (146); sh.removeFromLeft (10); cards[2] = sh;
    auto cells3 = [] (juce::Rectangle<int> c, std::initializer_list<Knob*> ks) { auto r = c.reduced (6, 0).withTrimmedTop (30).withTrimmedBottom (8); const int w = r.getWidth() / (int) ks.size(); for (auto* k : ks) placeKnob (*k, r.removeFromLeft (w), 58); };
    cells3 (cards[0], { amount, size, ring }); cells3 (cards[1], { position, air }); cells3 (cards[2], { mix, width });
    // output
    meterArea = { outArea.getRight() - 42, outArea.getY() + 17, 24, outArea.getHeight() - 35 };
    placeKnob (*output, { outArea.getX() + 14, outArea.getY() + 74, 138, 130 }, 92); matchButton.setBounds (outArea.getX() + 22, outArea.getBottom() - 49, 122, 32);
    if (dialog) dialog->setBounds (getLocalBounds());
}

void TransfusionPanel::paint (juce::Graphics& g)
{
    using J = juce::Justification;
    g.fillAll (pal::black); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    // header
    g.setColour (pal::text); g.setFont (fnt::title (36.0f, 0.1f)); g.drawText ("TRANSFUSION", 24, 30, 384, 44, J::centredLeft, false);
    g.setColour (pal::gold); g.setFont (fnt::ui (10.5f, 0.32f)); g.drawText ("ACOUSTIC PICKUP ENHANCER", 25, 76, 300, 16, J::centredLeft, false);
    g.setColour (pal::muted); g.setFont (fnt::mono (10.5f)); g.drawText ("v" JucePlugin_VersionString, 286, 76, 70, 16, J::centredLeft, false);
    g.setColour (pal::text); g.setFont (fnt::title (18.0f, 0.05f)); g.drawText ("CASTLE DANGER", 1000, 42, 216, 24, J::centredRight, false);
    g.setColour (pal::muted); g.setFont (fnt::ui (10.0f, 0.36f)); g.drawText ("MUSIC COMPANY", 1000, 67, 219, 14, J::centredRight, false);
    g.setColour (pal::card); g.fillRoundedRectangle (presetArea.toFloat(), 23.0f); g.setColour (pal::line); g.drawRoundedRectangle (presetArea.toFloat().reduced (0.5f), 23.0f, 1.0f); g.fillRect (presetArea.getX() + 243, presetArea.getY() + 12, 1, 22);

    // picture
    {
        juce::Graphics::ScopedSaveState save (g); juce::Path clip; clip.addRoundedRectangle (heroArea.toFloat().reduced (0.5f), 12.0f); g.reduceClipRegion (clip);
        const auto pic = heroArea.withHeight (386).withTrimmedLeft (1).withTrimmedRight (1).toFloat();
        const bool own = shownGuitar >= tf::kNumBodies; g.setColour (pal::black); g.fillRect (heroArea);
        if (own || shownRaw) g.drawImage (crest, pic);
        if (! own) { g.setOpacity (shownRaw ? 0.28f : 1.0f); g.drawImage (picture, pic); g.setOpacity (1.0f); }
        const auto bar = heroArea.withTop (heroArea.getBottom() - 84); g.setColour (pal::card); g.fillRect (bar); g.setColour (pal::line); g.fillRect (bar.withHeight (1));
        auto t = bar.reduced (64, 0).withTrimmedTop (20); const auto& b = tf::bodies()[(size_t) juce::jlimit (0, tf::kNumBodies - 1, shownGuitar)];
        g.setColour (pal::text); g.setFont (fnt::title (16.0f, 0.02f)); g.drawFittedText (own ? shownOwn : juce::String (b.name), t.removeFromTop (22), J::centred, 1, 0.7f);
        g.setColour (pal::soft); g.setFont (fnt::ui (12.0f)); g.drawFittedText (own ? "Your own impulse response." : b.note, t.withHeight (30), J::centredTop, 2, 0.9f);
    }
    g.setColour (pal::line); g.drawRoundedRectangle (heroArea.toFloat().reduced (0.5f), 12.0f, 1.0f);

    for (auto r : { guitarArea, analyzerArea, pickupArea, shapeArea, outArea }) drawPanel (g, r, pal::card);
    auto heading = [&g] (const char* s, int x, int y) { g.setColour (pal::text); g.setFont (fnt::title (20.0f, 0.06f)); g.drawText (s, x, y, 300, 28, J::centredLeft, false); };
    heading ("Guitar", guitarArea.getX() + 23, guitarArea.getY() + 18); heading ("Pickup", pickupArea.getX() + 21, pickupArea.getY() + 16); heading ("Shape the Sound", shapeArea.getX() + 23, shapeArea.getY() + 16); heading ("Output", outArea.getX() + 19, outArea.getY() + 16);
    g.setColour (pal::line); g.fillRect (shapeArea.getX() + 244, shapeArea.getY() + 30, shapeArea.getWidth() - 266, 1);
    g.setColour (pal::muted); g.setFont (fnt::ui (12.0f)); g.drawText ("What you recorded with", pickupArea.getRight() - 220, pickupArea.getY() + 22, 200, 18, J::centredRight, false);
    g.setColour (pal::line); g.fillRect (pickupArea.getX() + 21, pickupArea.getBottom() - 46, pickupArea.getWidth() - 42, 1);
    g.setColour (pal::soft); g.drawText ("Quack calms the hard piezo snap. Pick softens the attack.", pickupArea.getX() + 21, pickupArea.getBottom() - 36, pickupArea.getWidth() - 42, 18, J::centredLeft, true);
    const char* names[3][2] = { { "BODY", "size and resonance" }, { "MIC", "placement" }, { "ROOM", "space" } };
    for (int i = 0; i < 3; ++i)
    {
        drawPanel (g, cards[i], pal::inner); auto t = cards[i].reduced (14, 11).withHeight (17);
        g.setColour (pal::text); g.setFont (fnt::bold (11.0f, 0.1f)); g.drawText (names[i][0], t, J::centredLeft, false); g.setColour (pal::muted); g.setFont (fnt::ui (11.0f)); g.drawText (names[i][1], t, J::centredRight, false);
    }
    // meters
    for (int k = 0; k < 2; ++k)
    {
        const auto m = juce::Rectangle<float> ((float) meterArea.getX() + (float) k * 15.0f, (float) meterArea.getY(), 9.0f, (float) meterArea.getHeight()); g.setColour (pal::inner); g.fillRoundedRectangle (m, 4.5f);
        const float v = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (k ? meterR : meterL, -60.0f) / 60.0f); if (v > 0.02f) { const auto f = m.withTop (m.getBottom() - m.getHeight() * v); g.setColour ((k ? meterR : meterL) > 1.0f ? juce::Colour (0xffd9605a) : pal::gold); g.fillRoundedRectangle (f, 4.5f); }
    }
}

//==============================================================================
int TransfusionPanel::guitar() const { return juce::roundToInt (proc.apvts.getRawParameterValue ("guitar")->load()); }
void TransfusionPanel::setChoice (const char* id, int index)
{
    if (auto* p = proc.apvts.getParameter (id)) { const float v = p->convertTo0to1 ((float) index); if (std::abs (v - p->getValue()) > 1.0e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); } }
}
void TransfusionPanel::setGuitar (int g) { setChoice ("guitar", g); refreshGuitar(); }
bool TransfusionPanel::matchesFilter (int g) const { return filter == "All" || (filter == "Favorites" ? (favorites >> g & 1) != 0 : filter == tf::bodies()[(size_t) g].tone); }
void TransfusionPanel::stepGuitar (int d)
{
    std::vector<int> ids; for (int i = 0; i < tf::kNumBodies; ++i) if (matchesFilter (i)) ids.push_back (i);
    if (ids.empty()) for (int i = 0; i < tf::kNumBodies; ++i) ids.push_back (i);
    if (filter == "All" && proc.hasOwnIR()) ids.push_back (tf::kNumBodies);
    const auto it = std::find (ids.begin(), ids.end(), guitar()); const int n = (int) ids.size();
    setGuitar (ids[(size_t) (it == ids.end() ? 0 : ((int) (it - ids.begin()) + d + n) % n)]);
}
void TransfusionPanel::refreshGuitar()
{
    const int g = guitar(); const bool own = g >= tf::kNumBodies;
    if (g != shownGuitar && ! own)
    {
        int size = 0; const auto name = "guitar" + juce::String (g).paddedLeft ('0', 2) + "_jpg";
        if (auto* d = BinaryData::getNamedResource (name.toRawUTF8(), size)) picture = juce::ImageCache::getFromMemory (d, size);
    }
    shownGuitar = g; shownOwn = proc.getOwnIRName(); if (shownOwn.isEmpty()) shownOwn = "No IR loaded";
    for (int i = 0; i < cells.size(); ++i) { auto* c = cells[i]; c->chosen = i == g; c->star = (favorites >> i & 1) != 0; c->dim = ! matchesFilter (i); c->repaint(); }
    for (auto* f : filters) f->setToggleState (f->getButtonText() == filter, juce::dontSendNotification);
    starButton.setVisible (! own); starButton.setToggleState (! own && (favorites >> g & 1), juce::dontSendNotification);
    ownButton.setToggleState (own, juce::dontSendNotification); ownButton.setButtonText (proc.hasOwnIR() ? proc.getOwnIRName() : "Load your own IR");
    for (auto* k : { size, ring }) { k->slider.setEnabled (! own); k->slider.setAlpha (own ? 0.35f : 1.0f); k->label.setAlpha (own ? 0.35f : 1.0f); }
    analyzers.afterName = own ? shownOwn : juce::String (tf::bodies()[(size_t) g].name);
    repaint (heroArea);
}
void TransfusionPanel::ownIRClicked()
{
    if (! proc.hasOwnIR()) return chooseOwnIR();
    juce::PopupMenu m; m.setLookAndFeel (&lnf); m.addItem (1, "Use " + proc.getOwnIRName(), true, guitar() >= tf::kNumBodies); m.addItem (2, "Load another IR...");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&ownButton).withStandardItemHeight (32), [safe = juce::Component::SafePointer<TransfusionPanel> (this)] (int r) { if (safe == nullptr) return; if (r == 1) safe->setGuitar (tf::kNumBodies); if (r == 2) safe->chooseOwnIR(); });
}
void TransfusionPanel::chooseOwnIR()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose an impulse response", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<TransfusionPanel> (this)] (const juce::FileChooser& c)
    {
        const auto f = c.getResult(); if (safe == nullptr || f == juce::File()) return;
        juce::String problem; if (! safe->proc.loadOwnIR (f, problem)) safe->showMessage ("Couldn't load that IR", problem);
        safe->refreshGuitar();
    });
}

void TransfusionPanel::timerCallback()
{
    if (proc.presetVersion.load() != lastPresetVersion) { refreshPresetBox(); refreshGuitar(); }
    if (guitar() != shownGuitar) refreshGuitar();                        // automation or a preset moved it
    const int pu = juce::roundToInt (proc.apvts.getRawParameterValue ("pickup")->load()); if (pu != shownPickup) { shownPickup = pu; for (int i = 0; i < pickups.size(); ++i) pickups[i]->setToggleState (i == pu, juce::dontSendNotification); }
    const bool raw = proc.apvts.getRawParameterValue ("raw")->load() > 0.5f; if (raw != shownRaw) { shownRaw = raw; analyzers.raw = raw; rawButton.setButtonText (raw ? "RAW PICKUP" : "HEAR RAW"); repaint (heroArea); }
    const auto match = matchButton.getToggleState() ? "Level match on" : "Level match off"; if (matchButton.getButtonText() != match) matchButton.setButtonText (match);
    analyzers.update();
    auto fall = [] (float& shown, std::atomic<float>& live) { shown = std::max (live.exchange (0), shown * 0.86f); if (shown < 0.0005f) shown = 0; };
    const float a = meterL, b = meterR; fall (meterL, proc.outL); fall (meterR, proc.outR); if (a != meterL || b != meterR) repaint (meterArea.expanded (2));
}

//==============================================================================
void TransfusionPanel::refreshPresetBox()
{
    lastPresetVersion = proc.presetVersion.load(); userFiles = TransfusionProcessor::getUserPresets(); const auto current = proc.getCurrentPresetName();
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.addSeparator(); presetBox.addSectionHeading ("Your presets");
    if (userFiles.isEmpty()) { presetBox.addItem ("(none saved yet)", 999); presetBox.setItemEnabled (999, false); }
    for (int i = 0; i < userFiles.size(); ++i) presetBox.addItem (userFiles[i].getFileNameWithoutExtension(), kUserIdBase + i);
    chosenPreset = 0;
    for (int i = 0; i < userFiles.size() && chosenPreset == 0; ++i) if (userFiles[i] == TransfusionProcessor::fileForPresetName (current)) chosenPreset = kUserIdBase + i;
    for (int i = 0; i < proc.getNumPrograms() && chosenPreset == 0; ++i) if (proc.getProgramName (i) == current) chosenPreset = i + 1;
    presetBox.addSeparator(); if (chosenPreset >= kUserIdBase) presetBox.addItem ("Delete \"" + current + "\"...", kDeleteId);
    presetBox.addItem ("Show presets folder", kFolderId);
    if (chosenPreset != 0) presetBox.setSelectedId (chosenPreset, juce::dontSendNotification); else presetBox.setText (current, juce::dontSendNotification);
}
void TransfusionPanel::presetPicked (int id)
{
    if (id == kDeleteId || id == kFolderId)
    {
        if (chosenPreset != 0) presetBox.setSelectedId (chosenPreset, juce::dontSendNotification); else presetBox.setText (proc.getCurrentPresetName(), juce::dontSendNotification);
        if (id == kDeleteId) return confirmDelete();
        auto f = TransfusionProcessor::getUserPresetFolder(); if (! f.createDirectory() || ! f.startAsProcess()) showMessage ("Couldn't open the presets folder", "Your presets are in:\n" + f.getFullPathName());
        return;
    }
    if (id >= kUserIdBase && id - kUserIdBase < userFiles.size()) { if (! proc.loadUserPreset (userFiles[id - kUserIdBase])) showMessage ("Couldn't load that preset", "The file may be damaged or from another plugin."); }
    else if (id >= 1 && id <= proc.getNumPrograms()) proc.loadProgram (id - 1);
    else return;
    refreshPresetBox(); refreshGuitar();
}
void PresetMenu::showPopup()
{
    auto* root = getRootMenu(); if (root == nullptr || root->getNumItems() == 0) { juce::ComboBox::showPopup(); return; }
    juce::PopupMenu menu (*root); const int selected = getSelectedId();
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();) if (auto& item = it.getItem(); item.itemID != 0) item.isTicked = item.itemID == selected;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withItemThatMustBeVisible (selected).withInitiallySelectedItem (selected).withMinimumWidth (getWidth() + 40).withMaximumNumColumns (1).withStandardItemHeight (30),
        [safe = juce::Component::SafePointer<PresetMenu> (this)] (int result)
        {
            if (safe == nullptr) return;
            safe->hidePopup();                       // tells the box its list has closed; without this it never opens again
            if (result == 0) return;
            if (result == safe->getSelectedId()) { if (safe->onPick) safe->onPick (result); } else safe->setSelectedId (result, juce::sendNotificationSync);
        });
}
void TransfusionPanel::stepPreset (int delta)
{
    std::vector<int> ids; for (int i = 0; i < proc.getNumPrograms(); ++i) ids.push_back (i + 1); for (int i = 0; i < userFiles.size(); ++i) ids.push_back (kUserIdBase + i);
    const auto it = std::find (ids.begin(), ids.end(), chosenPreset); const int n = (int) ids.size();
    presetPicked (ids[(size_t) (it == ids.end() ? 0 : ((int) (it - ids.begin()) + delta + n) % n)]);
}
void TransfusionPanel::showDialog (const juce::String& title, const juce::String& message, bool withTextField, const juce::String& initialText, juce::StringArray names, std::function<void (int, const juce::String&)> onResult)
{
    juce::Component::SafePointer<TransfusionPanel> safe (this);
    dialog = std::make_unique<PresetDialog> (title, message, withTextField, initialText, names, [safe, onResult] (int index, const juce::String& text)
    {
        juce::MessageManager::callAsync ([safe, onResult, index, text] { if (safe == nullptr) return; safe->dialog.reset(); if (onResult) onResult (index, text); });
    });
    addAndMakeVisible (*dialog); dialog->setBounds (getLocalBounds());
}
void TransfusionPanel::promptSave()
{
    juce::Component::SafePointer<TransfusionPanel> safe (this);
    auto doSave = [safe] (const juce::String& name) { if (safe == nullptr) return; if (! safe->proc.saveUserPreset (name)) safe->showMessage ("Couldn't save the preset", "Transfusion couldn't write to:\n" + TransfusionProcessor::getUserPresetFolder().getFullPathName()); else safe->refreshPresetBox(); };
    showDialog ("Save Preset", "Name your preset:", true, chosenPreset >= kUserIdBase ? proc.getCurrentPresetName() : juce::String(), { "Save", "Cancel" }, [safe, doSave] (int button, const juce::String& text)
    {
        if (button != 0 || safe == nullptr) return; const auto name = text.trim();
        if (name.isEmpty()) return safe->showMessage ("Save Preset", "Please enter a name for the preset.");
        for (int i = 0; i < safe->proc.getNumPrograms(); ++i) if (safe->proc.getProgramName (i).equalsIgnoreCase (name)) return safe->showMessage ("Save Preset", "\"" + name + "\" is a built-in preset. Please choose another name.");
        if (TransfusionProcessor::fileForPresetName (name).existsAsFile())
            return safe->showDialog ("Replace Preset?", "You already have a preset named \"" + name + "\". Replace it with these settings?", false, {}, { "Replace", "Cancel" }, [doSave, name] (int b, const juce::String&) { if (b == 0) doSave (name); });
        doSave (name);
    });
}
void TransfusionPanel::openPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Open a Transfusion preset", TransfusionProcessor::getUserPresetFolder(), "*.transfusion");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<TransfusionPanel> (this)] (const juce::FileChooser& c)
    {
        const auto f = c.getResult(); if (safe == nullptr || f == juce::File()) return;
        if (! safe->proc.loadUserPreset (f)) safe->showMessage ("Couldn't open that preset", "The file may be damaged or from another plugin.");
        safe->refreshPresetBox(); safe->refreshGuitar();
    });
}
void TransfusionPanel::confirmDelete()
{
    if (chosenPreset < kUserIdBase || chosenPreset - kUserIdBase >= userFiles.size()) return;
    const auto file = userFiles[chosenPreset - kUserIdBase]; juce::Component::SafePointer<TransfusionPanel> safe (this);
    showDialog ("Delete Preset?", "Delete \"" + file.getFileNameWithoutExtension() + "\"? This can't be undone.", false, {}, { "Delete", "Cancel" }, [safe, file] (int b, const juce::String&) { if (b != 0 || safe == nullptr) return; file.deleteFile(); safe->refreshPresetBox(); });
}

PresetDialog::PresetDialog (const juce::String& t, const juce::String& m, bool withTextField, const juce::String& initialText, juce::StringArray names, std::function<void (int, const juce::String&)> cb)
    : title (t), message (m), hasField (withTextField), onClose (std::move (cb))
{
    setWantsKeyboardFocus (true);
    if (hasField)
    {
        field.setText (initialText, false); field.setInputRestrictions (60); field.setSelectAllWhenFocused (true); field.setFont (fnt::ui (14.0f)); field.setIndents (10, 8);
        field.onReturnKey = [this] { finish (0); }; field.onEscapeKey = [this] { finish ((int) buttons.size() - 1); }; addAndMakeVisible (field);
    }
    for (int i = 0; i < names.size(); ++i) { auto* b = buttons.add (new juce::TextButton (names[i].toUpperCase())); b->onClick = [this, i] { finish (i); }; addAndMakeVisible (b); }
}
void PresetDialog::parentHierarchyChanged()
{
    if (isShowing()) juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PresetDialog> (this)] { if (sp == nullptr) return; if (sp->hasField) sp->field.grabKeyboardFocus(); else sp->grabKeyboardFocus(); });
}
void PresetDialog::finish (int index) { if (onClose == nullptr) return; auto cb = std::move (onClose); onClose = nullptr; cb (index, field.getText()); }
bool PresetDialog::keyPressed (const juce::KeyPress& k) { if (k == juce::KeyPress::returnKey) finish (0); else if (k == juce::KeyPress::escapeKey) finish ((int) buttons.size() - 1); return true; }
void PresetDialog::resized()
{
    panel = getLocalBounds().withSizeKeepingCentre (420, hasField ? 200 : 180); auto r = panel.reduced (24, 20); r.removeFromTop (32); r.removeFromTop (hasField ? 28 : 56);
    if (hasField) field.setBounds (r.removeFromTop (34));
    auto row = r.removeFromBottom (32); for (int i = (int) buttons.size() - 1; i >= 0; --i) { buttons[i]->setBounds (row.removeFromRight (100)); row.removeFromRight (8); }
}
void PresetDialog::paint (juce::Graphics& g)
{
    g.fillAll (pal::black.withAlpha (0.8f)); drawPanel (g, panel, pal::card); g.setColour (pal::gold); g.drawRoundedRectangle (panel.toFloat().reduced (0.5f), 12.0f, 1.0f);
    auto r = panel.reduced (24, 20); g.setColour (pal::text); g.setFont (fnt::title (18.0f, 0.04f)); g.drawText (title, r.removeFromTop (32), juce::Justification::centredLeft);
    g.setColour (pal::soft); g.setFont (fnt::ui (13.0f)); g.drawFittedText (message, r.removeFromTop (hasField ? 24 : 56), juce::Justification::topLeft, 3);
}

//==============================================================================
// Resizable from 60% to 150% (drag the corner), opening at a size that fits the screen
TransfusionEditor::TransfusionEditor (TransfusionProcessor& p) : AudioProcessorEditor (&p), panel (p), proc (p)
{
    constexpr int W = TransfusionPanel::kW, H = TransfusionPanel::kH; addAndMakeVisible (panel); setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 6 / 10, H * 6 / 10, W * 3 / 2, H * 3 / 2);
    int w = proc.editorWidth.load();
    if (w <= 0) { w = W; if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) w = juce::jlimit (W * 6 / 10, W, juce::roundToInt ((d->userBounds.getHeight() - 90.0f) * (float) W / (float) H)); }
    setSize (w, juce::roundToInt ((double) w * H / W)); ready = true;
}
void TransfusionEditor::paint (juce::Graphics& g) { g.fillAll (pal::black); }
void TransfusionEditor::resized()
{
    panel.setBounds (0, 0, TransfusionPanel::kW, TransfusionPanel::kH);
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) TransfusionPanel::kW, (float) getHeight() / (float) TransfusionPanel::kH));
    if (ready) proc.editorWidth.store (getWidth());
}
