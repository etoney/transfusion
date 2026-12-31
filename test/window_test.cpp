// Plugin and window checks (Linux, needs a display such as Xvfb). Exit code 0 = pass. Pass a folder to save pictures of the window,
// and a raw track to play for the main one.
#include <map>
#include <sstream>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#define private public
#define protected public
#include "../Source/PluginEditor.h"
#undef private
#undef protected
#include <dlfcn.h>
static int fails = 0; static int xerr (void*, void*) { return 0; }
static void check (bool ok, const juce::String& what) { printf ("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++fails; }
static void wait (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static bool menuOpen() { for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i) { auto* c = juce::Desktop::getInstance().getComponent (i); if (c->isVisible() && c->getName() == "menu") return true; } return false; }
static void click (juce::Component& c) { auto now = juce::Time::getCurrentTime(); juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), { 10.f, 10.f }, juce::ModifierKeys::leftButtonModifier, 1.f, 0, 0, 0, 0, &c, &c, now, { 10.f, 10.f }, now, 1, false); c.mouseDown (e); c.mouseUp (e); }
static void shot (juce::Component& c, const juce::File& f, float scale = 1) { f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, scale), o); }
static void set (TransfusionProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float get (TransfusionProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
static void play (TransfusionProcessor& p, juce::AudioBuffer<float>* keep = nullptr, int blocks = 200, bool bounce = false)
{
    juce::Random r (5); juce::MidiBuffer m; double e = 0, ph[24] {}; for (int b = 0; b < blocks; ++b)
    {
        juce::AudioBuffer<float> x (2, 256); for (int i = 0; i < 256; ++i) { const int t = b * 256 + i; if (t % 14400 == 0) e = 1; e *= .99992; double s = 0; for (int h = 1; h < 24; ++h) { ph[h] += 130.8 * h * 2 * juce::MathConstants<double>::pi / 48000; s += std::sin (ph[h]) * std::pow (e, 1 + h * .4) / (1 + h * .4); } s = s * .25 + (r.nextDouble() - .5) * .02 * std::pow (e, 30); x.setSample (0, i, (float) s); x.setSample (1, i, (float) s); }
        p.processBlock (x, m); if (keep) for (int c = 0; c < 2; ++c) keep->copyFrom (c, b * 256, x, c, 0, 256); if (! bounce && b % 8 == 0) wait (4);
    }
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; if (auto* h = dlopen ("libX11.so.6", RTLD_NOW)) ((void* (*) (int (*) (void*, void*))) dlsym (h, "XSetErrorHandler")) (xerr); setvbuf (stdout, nullptr, _IOLBF, 0);
    const juce::File out = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File();
    TransfusionProcessor p; p.setPlayConfigDetails (2, 2, 48000, 256); p.prepareToPlay (48000, 256);
    { TransfusionEditor e (p); e.setVisible (true); e.addToDesktop (0); wait (200); auto& P = e.panel; e.setSize (1240, 920);
      if (argc > 2) // a 48 kHz mono float track: a truer picture of the analyzers than the test notes
      { juce::MemoryBlock d; juce::File (juce::String (argv[2])).loadFileAsData (d); const auto* f = static_cast<const float*> (d.getData()); const int n = (int) (d.getSize() / 4); juce::MidiBuffer m; for (int i = 0; i + 256 <= n; i += 256) { juce::AudioBuffer<float> x (2, 256); for (int c = 0; c < 2; ++c) x.copyFrom (c, 0, f + i, 256); p.processBlock (x, m); if (i % 1536 == 0) { P.tick(); wait (1); } } }
      else play (p);
      wait (60); if (out.isDirectory()) shot (e, out.getChildFile ("window.png"), argc > 2 ? 1.6f : 1.0f);
      for (int k = 0; k < 8; ++k) { juce::Desktop::setMousePosition ({ 560, 120 }); wait (50); click (P.presetBox); wait (250); check (menuOpen(), "preset menu opens, try " + juce::String (k + 1)); if (k == 1 && out.isDirectory()) for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i) if (auto* c = juce::Desktop::getInstance().getComponent (i); c->getName() == "menu") shot (*c, out.getChildFile ("menu.png")); for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i) if (auto* c = juce::Desktop::getInstance().getComponent (i); c->getName() == "menu") c->exitModalState (k + 1); wait (200); }
      check (p.getCurrentPresetName() == "Nylon Style", "menu picks load the preset: " + p.getCurrentPresetName());
      set (p, "pickup", 2); set (p, "outDb", -3); int bad = 0;
      for (int i = 0; i < p.getNumPrograms(); ++i) { P.stepPreset (1); wait (60); const auto& f = *std::find_if (tf::factoryPresets().begin(), tf::factoryPresets().end(), [&] (auto& x) { return p.getCurrentPresetName() == x.name; }); for (auto& [id, v] : f.values) if (std::abs (get (p, id) - v) > .001f) { ++bad; printf ("     %s %s wants %g has %g\n", f.name, id, v, get (p, id)); } for (auto& k : P.knobs) if (std::abs (k->slider.getValue() - get (p, k->slider.getComponentID().toRawUTF8())) > .01) ++bad; if (P.shownGuitar != (int) get (p, "guitar")) ++bad; }
      check (bad == 0, "every preset sets every knob and the guitar"); check (get (p, "pickup") == 2 && std::abs (get (p, "outDb") + 3) < .01f, "presets leave Pickup and Output alone");
      set (p, "pickup", 0); set (p, "outDb", 0); P.cells[5]->triggerClick(); wait (150); check ((int) get (p, "guitar") == 5, "clicking a guitar picks it"); P.stepGuitar (1); wait (50); check ((int) get (p, "guitar") == 6, "the arrow goes to the next one");
      P.filters[2]->triggerClick(); wait (100); P.stepGuitar (1); wait (50); check (juce::String (tf::bodies()[(size_t) get (p, "guitar")].tone) == "Bright", "the arrows stay inside the filter"); P.filters[0]->triggerClick(); wait (100);
      P.promptSave(); wait (100); if (out.isDirectory()) shot (e, out.getChildFile ("save.png")); P.dialog->finish (1); wait (100); check (P.dialog == nullptr, "the Save box closes");
      set (p, "raw", 1); play (p, nullptr, 60); wait (80); if (out.isDirectory()) shot (e, out.getChildFile ("raw.png")); set (p, "raw", 0);
      // your own IR
      auto wav = juce::File::createTempFile (".wav"); { std::unique_ptr<juce::OutputStream> os (wav.createOutputStream()); juce::WavAudioFormat w; std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (os.get(), 44100, 1, 24, {}, 0)); os.release(); juce::AudioBuffer<float> b (1, 4096); auto h = tf::bodyIR (tf::bodies()[8], 44100); for (int i = 0; i < 4096; ++i) b.setSample (0, i, (float) h[(size_t) i]); wr->writeFromAudioSampleBuffer (b, 0, 4096); }
      juce::String problem; check (p.loadOwnIR (wav, problem) && (int) get (p, "guitar") == tf::kNumBodies, "loading an IR selects it " + problem); wait (100); check (! P.size->slider.isEnabled(), "Size and Ring rest while your IR is in use"); play (p, nullptr, 60); wait (80); if (out.isDirectory()) shot (e, out.getChildFile ("own.png"));
      auto junk = juce::File::createTempFile (".wav"); junk.replaceWithText ("not audio"); check (! p.loadOwnIR (junk, problem) && problem.isNotEmpty(), "a broken file is refused: " + problem); junk.deleteFile(); wav.deleteFile();
      e.setSize (744, 552); wait (60); if (out.isDirectory()) shot (e, out.getChildFile ("small.png")); }
    // songs and presets come back the same, own IR included
    set (p, "quack", .33f); set (p, "size", -.4f); juce::MemoryBlock song; p.getStateInformation (song); TransfusionProcessor q; q.setPlayConfigDetails (2, 2, 48000, 256); q.setStateInformation (song.getData(), (int) song.getSize()); q.prepareToPlay (48000, 256);
    bool same = q.getOwnIRName() == p.getOwnIRName() && q.ownAudio == p.ownAudio && q.getCurrentPresetName() == p.getCurrentPresetName(); for (auto* a : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (a)) same = same && std::abs (get (p, r->getParameterID().toRawUTF8()) - get (q, r->getParameterID().toRawUTF8())) < 1e-4f; check (same, "a song reopens with the same settings and IR");
    const auto home = TransfusionProcessor::getUserPresetFolder(); printf ("     presets folder %s\n", home.getFullPathName().toRawUTF8()); check (p.saveUserPreset ("window test"), "saving a preset"); set (p, "guitar", 0); set (p, "quack", 1); check (p.loadUserPreset (TransfusionProcessor::fileForPresetName ("window test")) && (int) get (p, "guitar") == tf::kNumBodies && std::abs (get (p, "quack") - .33f) < .001f, "loading it back"); TransfusionProcessor::fileForPresetName ("window test").deleteFile();
    { // a bounce with automation is the same twice
      auto bounce = [&] (juce::AudioBuffer<float>& k) { TransfusionProcessor b; b.setPlayConfigDetails (2, 2, 48000, 256); b.setNonRealtime (true); b.prepareToPlay (48000, 256); juce::MidiBuffer m; juce::AudioBuffer<float> x (2, 256); juce::Random r (9); for (int i = 0; i < 300; ++i) { set (b, "guitar", (float) (i / 20 % 12)); set (b, "size", std::sin (i * .05f)); for (int s = 0; s < 256; ++s) { const float v = (r.nextFloat() - .5f) * .2f; x.setSample (0, s, v); x.setSample (1, s, v); } b.processBlock (x, m); for (int c = 0; c < 2; ++c) k.copyFrom (c, i * 256, x, c, 0, 256); } };
      juce::AudioBuffer<float> a (2, 300 * 256), b (2, 300 * 256); bounce (a); bounce (b); float d = 0; for (int i = 0; i < a.getNumSamples(); ++i) d = std::max (d, std::abs (a.getSample (0, i) - b.getSample (0, i))); check (d == 0 && a.getMagnitude (0, a.getNumSamples()) > .01f, "two bounces with automation are identical"); }
    { TransfusionProcessor b; for (double r : { 44100., 88200., 192000., 48000. }) { b.setPlayConfigDetails (1, 1, r, 64); b.prepareToPlay (r, 64); juce::AudioBuffer<float> x (1, 64); juce::MidiBuffer m; float pk = 0; for (int i = 0; i < 200; ++i) { for (int s = 0; s < 64; ++s) x.setSample (0, s, .2f * std::sin ((i * 64 + s) * .02f)); b.processBlock (x, m); pk = std::max (pk, x.getMagnitude (0, 64)); } check (pk > .02f && pk < 1.5f, "mono at " + juce::String (r)); } }
    printf ("%d failed\n", fails); fflush (stdout); _Exit (fails);
}
