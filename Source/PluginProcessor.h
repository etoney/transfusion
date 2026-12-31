#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
#include "Presets.h"
#include <map>

class TransfusionProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    TransfusionProcessor();
    ~TransfusionProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Transfusion"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.8; }

    int getNumPrograms() override { return (int) tf::factoryPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override {}         // the HOST's program change: ignored (see .cpp)
    void loadProgram (int index);                    // our own preset menu
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;
    tf::Engine engine;
    std::atomic<float> inLevel { 0 }, outL { 0 }, outR { 0 };

    // ---- your own IR (kept inside the song and inside saved presets, so nothing goes missing when a file moves)
    bool loadOwnIR (const juce::File&, juce::String& problem);
    juce::String getOwnIRName() const { const juce::ScopedLock sl (ownLock); return ownName; }
    bool hasOwnIR() const { const juce::ScopedLock sl (ownLock); return ! ownAudio.empty(); }

    // ---- presets and favorites
    static juce::File getDataFolder();
    static juce::File getUserPresetFolder() { return getDataFolder().getChildFile ("Presets"); }
    static juce::Array<juce::File> getUserPresets();
    static juce::File fileForPresetName (const juce::String& name);
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File&);
    juce::String getCurrentPresetName() const { return currentPresetName; }
    std::atomic<int> presetVersion { 0 };            // bumped whenever a preset is loaded or saved
    std::atomic<int> editorWidth { 0 };
    static uint32_t loadFavorites();                 // one bit for each guitar, shared by every song
    static void saveFavorites (uint32_t);

private:
    static bool belongsToYou (const juce::String& id) { return id == "pickup" || id == "outDb" || id == "match" || id == "raw"; }
    void applyPresetValues (const std::map<juce::String, float>&, bool everything);
    tf::Params readParams() const;
    void run() override;                             // builds guitar responses off the audio thread
    void refreshOwnIR();                             // hands the loaded file to the engine at the current sample rate
    void writeOwnIR (juce::XmlElement&) const;
    void readOwnIR (const juce::XmlElement*);

    struct Ptrs { std::atomic<float>* guitar, * pickup, * quack, * pick, * amount, * size, * ring, * position, * air, * mix, * width, * outDb, * match, * raw; } ptr;
    juce::CriticalSection ownLock, buildLock;        // buildLock: one builder at a time (thread, bounce or prepare)
    std::vector<float> ownAudio; double ownRate = 0; juce::String ownName;
    std::atomic<bool> ownChanged { false }, prepared { false };
    int currentProgram = 0; juce::String currentPresetName { "Full Strum" };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransfusionProcessor)
};
