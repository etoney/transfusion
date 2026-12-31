#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout TransfusionProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    enum Unit { percent, signedPercent, decibels };
    auto add = [&] (const char* id, const char* name, float lo, float hi, float def, Unit u)
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi), def, AudioParameterFloatAttributes()
            .withStringFromValueFunction ([u] (float v, int)
            {
                if (u == decibels) { const float r = std::round (v * 10) / 10; return (r > 0 ? "+" : "") + String (r == 0 ? 0.f : r, 1) + " dB"; }
                const int n = roundToInt (v * 100); return u == signedPercent ? (n > 0 ? "+" : "") + String (n) : String (n) + "%";
            })
            .withValueFromStringFunction ([u] (const String& t) { const float v = t.retainCharacters ("-+.0123456789").getFloatValue(); return u == decibels ? v : v / 100; })));
    };
    StringArray guitars, pickups;
    for (auto& b : tf::bodies()) guitars.add (b.name);
    guitars.add ("Your own IR");
    for (auto& p : tf::pickups()) pickups.add (p.name);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "guitar", 1 }, "Guitar", guitars, 0));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "pickup", 1 }, "Pickup", pickups, 0));
    add ("quack", "Quack", 0, 1, .5f, percent);
    add ("pick", "Pick", 0, 1, .25f, percent);
    add ("amount", "Body Amount", 0, 1, .8f, percent);
    add ("size", "Body Size", -1, 1, 0, signedPercent);
    add ("ring", "Body Ring", 0, 1, .5f, percent);
    add ("position", "Mic Position", 0, 1, .35f, percent);
    add ("air", "Mic Air", -6, 9, 0, decibels);
    add ("mix", "Room Mix", 0, 1, .15f, percent);
    add ("width", "Room Width", 0, 1, .4f, percent);
    add ("outDb", "Output", -24, 12, 0, decibels);
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "match", 1 }, "Level Match", true));
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "raw", 1 }, "Hear Raw", false));
    return { ps.begin(), ps.end() };
}

TransfusionProcessor::TransfusionProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Transfusion guitars"), apvts (*this, nullptr, "TRANSFUSION", createLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    ptr = { p ("guitar"), p ("pickup"), p ("quack"), p ("pick"), p ("amount"), p ("size"), p ("ring"), p ("position"), p ("air"), p ("mix"), p ("width"), p ("outDb"), p ("match"), p ("raw") };
}
TransfusionProcessor::~TransfusionProcessor() { stopThread (3000); }

tf::Params TransfusionProcessor::readParams() const
{
    tf::Params q;
    q.guitar = juce::roundToInt (ptr.guitar->load()); q.pickup = juce::roundToInt (ptr.pickup->load());
    q.quack = ptr.quack->load(); q.pick = ptr.pick->load(); q.amount = ptr.amount->load(); q.size = ptr.size->load(); q.ring = ptr.ring->load();
    q.position = ptr.position->load(); q.air = ptr.air->load(); q.mix = ptr.mix->load(); q.width = ptr.width->load(); q.outDb = ptr.outDb->load();
    q.match = ptr.match->load() > .5f; q.raw = ptr.raw->load() > .5f;
    return q;
}

bool TransfusionProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet(); const auto& out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void TransfusionProcessor::prepareToPlay (double sampleRate, int)
{
    stopThread (3000);
    const juce::ScopedLock sl (buildLock);
    {
        const juce::ScopedLock ol (ownLock);
        engine.setOwnIR (tf::prepareOwnIR (ownAudio, ownRate, sampleRate)); ownChanged = false;
    }
    engine.params = readParams();
    engine.prepare (sampleRate);
    setLatencySamples (0);
    prepared = true;
    startThread (juce::Thread::Priority::normal);
}

void TransfusionProcessor::refreshOwnIR()
{
    if (! ownChanged.exchange (false)) return;
    const juce::ScopedLock ol (ownLock);
    engine.setOwnIR (tf::prepareOwnIR (ownAudio, ownRate, engine.rate()));
}

void TransfusionProcessor::run()
{
    while (! threadShouldExit())
    {
        if (! isNonRealtime())
        {
            const juce::ScopedLock sl (buildLock);
            refreshOwnIR();
            const auto want = engine.shapeOf (readParams());
            if (engine.needsBuild (want)) engine.build (want);
        }
        wait (12);
    }
}

void TransfusionProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(); if (n == 0) return;
    engine.params = readParams();
    if (isNonRealtime())                             // bouncing: build in line, so every bounce is the same
    {
        const juce::ScopedLock sl (buildLock);
        refreshOwnIR();
        const auto want = engine.shapeOf (engine.params);
        if (engine.needsBuild (want)) engine.build (want);
    }
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);   // mono in, stereo out
    float* L = buffer.getWritePointer (0); float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    auto meter = [n] (std::atomic<float>& m, const float* x) { const auto r = juce::FloatVectorOperations::findMinAndMax (x, n); m.store (std::max (m.load() * std::exp (-n / 9600.f), std::max (-r.getStart(), r.getEnd()))); };
    meter (inLevel, L);
    engine.process (L, R, n);
    meter (outL, L); meter (outR, R ? R : L);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
}

//==============================================================================
const juce::String TransfusionProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, getNumPrograms()) ? tf::factoryPresets()[(size_t) i].name : ""; }

// The HOST's program change is ignored on purpose. Fender Studio Pro and some other hosts send a remembered one after
// reopening a song, or when playback starts, which would throw away the saved settings. Presets change only from the
// plugin's own menu or when a song loads.
void TransfusionProcessor::loadProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index; currentPresetName = getProgramName (index);
    std::map<juce::String, float> v; for (auto& [id, x] : tf::factoryPresets()[(size_t) index].values) v[id] = x;
    applyPresetValues (v, false);
    ++presetVersion;
}

void TransfusionProcessor::applyPresetValues (const std::map<juce::String, float>& values, bool everything)
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID(); const auto it = values.find (id);
            if (belongsToYou (id) && (! everything || it == values.end())) continue;
            const auto& range = rp->getNormalisableRange();
            const float norm = it != values.end() ? rp->convertTo0to1 (juce::jlimit (range.start, range.end, it->second)) : rp->getDefaultValue();
            if (std::abs (rp->getValue() - norm) < 1.0e-7f) continue;
            rp->beginChangeGesture(); rp->setValueNotifyingHost (norm); rp->endChangeGesture();
        }
}

juce::File TransfusionProcessor::getDataFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Castle Danger").getChildFile ("Transfusion");
}
juce::Array<juce::File> TransfusionProcessor::getUserPresets()
{
    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.transfusion");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    return files;
}
juce::File TransfusionProcessor::fileForPresetName (const juce::String& name) { return getUserPresetFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".transfusion"); }

bool TransfusionProcessor::saveUserPreset (const juce::String& raw)
{
    const auto name = raw.trim(); if (name.isEmpty()) return false;
    const auto file = fileForPresetName (name);
    if (! file.getParentDirectory().createDirectory()) return false;
    juce::XmlElement xml ("TransfusionPreset");
    xml.setAttribute ("name", name); xml.setAttribute ("pluginVersion", JucePlugin_VersionString);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != "raw") { auto* e = xml.createNewChildElement ("PARAM"); e->setAttribute ("id", rp->getParameterID()); e->setAttribute ("value", (double) rp->convertFrom0to1 (rp->getValue())); }
    if (juce::roundToInt (ptr.guitar->load()) >= tf::kNumBodies) writeOwnIR (xml);
    if (! xml.writeTo (file)) return false;
    currentPresetName = name; ++presetVersion;
    return true;
}

bool TransfusionProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("TransfusionPreset")) return false;
    std::map<juce::String, float> v;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        if (apvts.getParameter (e->getStringAttribute ("id")) != nullptr && e->getStringAttribute ("value").containsAnyOf ("0123456789")) v[e->getStringAttribute ("id")] = (float) e->getDoubleAttribute ("value");
    if (auto* ir = xml->getChildByName ("OWNIR")) readOwnIR (ir);
    applyPresetValues (v, true);
    currentPresetName = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    ++presetVersion;
    return true;
}

uint32_t TransfusionProcessor::loadFavorites() { return (uint32_t) getDataFolder().getChildFile ("favorites.txt").loadFileAsString().getLargeIntValue(); }
void TransfusionProcessor::saveFavorites (uint32_t bits) { if (getDataFolder().createDirectory()) getDataFolder().getChildFile ("favorites.txt").replaceWithText (juce::String ((juce::int64) bits)); }

//==============================================================================
bool TransfusionProcessor::loadOwnIR (const juce::File& file, juce::String& problem)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
    if (r == nullptr) { problem = "Transfusion couldn't read that file. Use a WAV, AIFF or FLAC impulse response."; return false; }
    if (r->sampleRate <= 0 || r->lengthInSamples < 16) { problem = "That file is empty."; return false; }
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 2));
    juce::AudioBuffer<float> b ((int) r->numChannels, n);
    if (! r->read (&b, 0, n, 0, true, true)) { problem = "Transfusion couldn't read that file."; return false; }
    std::vector<float> x ((size_t) n);                // the first channel: a guitar body response is a mono thing, and summing two mics can hollow it out
    juce::FloatVectorOperations::copy (x.data(), b.getReadPointer (0), n);
    const float pk = b.getMagnitude (0, 0, n);
    if (pk < 1.0e-5f) { problem = "That file is silent."; return false; }
    size_t start = 0; while (std::abs (x[start]) < pk * .1f) ++start;   // keep the attack and a quarter of a second
    start -= std::min<size_t> (start, 32); x.erase (x.begin(), x.begin() + (std::ptrdiff_t) start);
    x.resize (std::min (x.size(), (size_t) (r->sampleRate * .25)));
    { const juce::ScopedLock sl (ownLock); ownAudio = std::move (x); ownRate = r->sampleRate; ownName = file.getFileNameWithoutExtension(); }
    ownChanged = true;
    if (auto* g = apvts.getParameter ("guitar")) { g->beginChangeGesture(); g->setValueNotifyingHost (1.0f); g->endChangeGesture(); }
    return true;
}

void TransfusionProcessor::writeOwnIR (juce::XmlElement& parent) const
{
    const juce::ScopedLock sl (ownLock); if (ownAudio.empty()) return;
    auto* e = parent.createNewChildElement ("OWNIR");
    e->setAttribute ("name", ownName); e->setAttribute ("rate", ownRate);
    e->addTextElement (juce::Base64::toBase64 (ownAudio.data(), ownAudio.size() * sizeof (float)));
}
void TransfusionProcessor::readOwnIR (const juce::XmlElement* e)
{
    std::vector<float> x; double rate = 0; juce::String name;
    if (e != nullptr)
    {
        juce::MemoryOutputStream m; rate = e->getDoubleAttribute ("rate"); name = e->getStringAttribute ("name");
        if (juce::Base64::convertFromBase64 (m, e->getAllSubText().trim()) && m.getDataSize() >= 64 && m.getDataSize() < 4 * 1024 * 1024 && rate > 1000 && rate < 1000000)
        {
            x.resize (m.getDataSize() / sizeof (float)); std::memcpy (x.data(), m.getData(), x.size() * sizeof (float));
            for (auto& v : x) if (! std::isfinite (v)) v = 0;
        }
    }
    { const juce::ScopedLock sl (ownLock); ownAudio = std::move (x); ownRate = rate; ownName = name; }
    ownChanged = true;
}

void TransfusionProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr); state.setProperty ("presetName", currentPresetName, nullptr);
    state.setProperty ("editorWidth", editorWidth.load(), nullptr); state.setProperty ("learnedDb", engine.getLearned(), nullptr);
    if (auto xml = state.createXml()) { writeOwnIR (*xml); copyXmlToBinary (*xml, dest); }
}
void TransfusionProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    readOwnIR (xml->getChildByName ("OWNIR"));
    if (auto* ir = xml->getChildByName ("OWNIR")) xml->removeChildElement (ir, true);
    auto vt = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) vt.getProperty ("program", 0));
    currentPresetName = vt.getProperty ("presetName", getProgramName (currentProgram)).toString();
    editorWidth.store ((int) vt.getProperty ("editorWidth", 0));
    if (vt.hasProperty ("learnedDb")) engine.setLearned ((float) vt.getProperty ("learnedDb"));
    apvts.replaceState (vt);
    ++presetVersion;
}

juce::AudioProcessorEditor* TransfusionProcessor::createEditor() { return new TransfusionEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TransfusionProcessor(); }
