// Offline checks of the sound engine (no JUCE). Exit code 0 = pass.
//   engine_test                 run the checks
//   engine_test demo.f32 out/   also render a raw mono float track (48 kHz) through every guitar, as WAV files
#include "../Source/Engine.h"
#include <chrono>
#include <cstdio>
#include <string>
using namespace tf;
static int fails = 0;
static void check (bool ok, const char* what, double v) { printf ("%s %-58s %g\n", ok ? "ok  " : "FAIL", what, v); if (! ok) ++fails; }
static double db (double x) { return 20 * std::log10 (std::max (1e-12, x)); }
static double weighted (const std::vector<float>& x, double fs, size_t from) { Biquad a ({ 'h', 1680, 4, .707 }, fs), b ({ 'c', 38, 0, .5 }, fs); double s = 0; for (size_t i = 0; i < x.size(); ++i) { const double v = b.tick (a.tick (x[i])); if (i >= from) s += v * v; } return std::sqrt (s / (double) (x.size() - from)); }
static std::vector<float> plucks (double fs, double sec, float level = .3f)      // a plain decaying-harmonics stand-in for a track
{
    std::vector<float> x ((size_t) (fs * sec)); const double notes[] = { 110, 165, 220, 262, 330, 262, 220, 165 };
    for (int n = 0; n * .25 < sec; ++n) { const double f = notes[n % 8]; for (int h = 1; h < 24; ++h) for (size_t i = (size_t) (n * .25 * fs), k = 0; i < x.size() && k < fs * .5; ++i, ++k) x[i] += (float) (level / (h * .7 + 1) * std::sin (2 * kPi * f * h * k / fs) * std::exp (-(double) k / fs * (3 + h * .7))); }
    return x;
}
static void run (Engine& e, std::vector<float>& L, std::vector<float>* R, int block)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block) { if (e.needsBuild (e.wanted())) e.build (e.wanted()); const int n = (int) std::min ((size_t) block, L.size() - i); e.process (&L[i], R ? &(*R)[i] : nullptr, n); }
}
static void wav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int fs)
{
    FILE* f = fopen (path.c_str(), "wb"); if (! f) return; const uint32_t n = (uint32_t) L.size() * 6; auto u32 = [f] (uint32_t v) { fwrite (&v, 4, 1, f); }; auto u16 = [f] (uint16_t v) { fwrite (&v, 2, 1, f); };
    fwrite ("RIFF", 1, 4, f); u32 (36 + n); fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (2); u32 ((uint32_t) fs); u32 ((uint32_t) fs * 6); u16 (6); u16 (24); fwrite ("data", 1, 4, f); u32 (n);
    for (size_t i = 0; i < L.size(); ++i) for (float v : { L[i], R[i] }) { const int s = (int) std::lround (std::clamp (v, -1.f, 1.f) * 8388607); fwrite (&s, 3, 1, f); }
    fclose (f);
}
int main (int argc, char** argv)
{
    if (argc == 2 && std::string (argv[1]) == "--irs") { for (auto& b : bodies()) { auto h = bodyIR (b, 48000); fwrite (h.data(), 8, h.size(), stdout); } return 0; }

    { // the partitioned convolver is exact, and has no latency
        const int N = 8192; auto h = bodyIR (bodies()[3], 48000); Convolver c; c.prepare (64, N, true); Kernel k; k.allocate (64, N); k.set (h.data(), N, c.transform()); Convolver::Tail t; t.prepare (64);
        Rng r (1); std::vector<float> x (12000); for (auto& v : x) v = (float) (r() * 2 - 1); double worst = 0;
        for (size_t i = 0; i < x.size(); ++i) { c.push (x[i]); const float y = c.read (k, t); if (c.advance()) c.makeTail (k, t); if (i % 37 == 0) { double d = 0; for (size_t j = 0; j <= i && j < (size_t) N; ++j) d += h[j] * x[i - j]; worst = std::max (worst, std::abs (d - y)); } }
        check (worst < 2e-5, "convolver error against direct sum", worst);
    }
    { // the late (room) form is the same thing one block later
        const int N = 5000, B = 256; Rng r (2); std::vector<double> h (N); for (auto& v : h) v = r() - .5; Convolver c; c.prepare (B, N, false); Kernel k; k.allocate (B, N); k.set (h.data(), N, c.transform()); Convolver::Tail t; t.prepare (B);
        std::vector<float> x (9000); for (auto& v : x) v = (float) (r() - .5); double worst = 0;
        for (size_t i = 0; i < x.size(); ++i) { const float y = c.read (k, t); c.push (x[i]); if (c.advance()) c.makeTail (k, t); if (i >= B && i % 41 == 0) { double d = 0; for (size_t j = 0; j <= i - B && j < N; ++j) d += h[j] * x[i - B - j]; worst = std::max (worst, std::abs (d - y)); } }
        check (worst < 1e-3, "room convolver error", worst);
    }
    for (double fs : { 44100., 48000., 96000. }) // level match, every guitar, three sample rates
    {
        double worst = 0; auto src = plucks (fs, 9); const double in = weighted (src, fs, (size_t) (4 * fs));
        for (int g = 0; g < kNumBodies; ++g) { if (fs != 48000 && g % 5) continue; Engine e; e.params.guitar = g; e.prepare (fs); auto L = src, R = src; run (e, L, &R, 480); std::vector<float> m (L); for (size_t i = 0; i < m.size(); ++i) m[i] = .5f * (L[i] + R[i]); const double d = db (weighted (m, fs, (size_t) (4 * fs)) / in); if (std::abs (d) > std::abs (worst)) worst = d; }
        check (std::abs (worst) < 1, ("level match, worst dB at " + std::to_string ((int) fs)).c_str(), worst);
    }
    { // blocks of any size give the same sound; mono works
        auto src = plucks (48000, 3); Engine a, b; a.prepare (48000); b.prepare (48000); auto x = src, xr = src, y = src, yr = src; run (a, x, &xr, 512); run (b, y, &yr, 37); double w = 0; for (size_t i = 0; i < x.size(); ++i) w = std::max (w, (double) std::abs (x[i] - y[i])); check (w < 1e-6, "block size changes the sound by", w);
        Engine m; m.prepare (48000); auto z = src; run (m, z, nullptr, 256); double pk = 0; for (float v : z) pk = std::max (pk, (double) std::abs (v)); check (pk > .05 && pk < 2, "mono peak", pk);
        double s = 0, d = 0; for (size_t i = 48000; i < x.size(); ++i) { s += (x[i] + xr[i]) * (x[i] + xr[i]); d += (x[i] - xr[i]) * (x[i] - xr[i]); } check (d > 0 && d < s * .25, "side to mid energy at Width 40%", d / s);
    }
    { // Hear Raw returns the input untouched
        auto src = plucks (48000, 1), L = src, R = src; Engine e; e.params.raw = true; e.prepare (48000); run (e, L, &R, 128); double w = 0; for (size_t i = 0; i < src.size(); ++i) w = std::max (w, (double) std::abs (L[i] - src[i])); check (w < 1e-6, "Hear Raw differs from the input by", w);
    }
    { // sweeping everything never clicks, blows up or goes silent
        std::vector<float> L (48000 * 8), R; for (size_t i = 0; i < L.size(); ++i) L[i] = .25f * (float) std::sin (2 * kPi * 220 * i / 48000.); R = L; Engine e; e.params.quack = e.params.pick = 0; e.prepare (48000); double jump = 0, pk = 0;
        for (size_t i = 0; i < L.size(); i += 256) { const double t = i / 48000.; e.params.guitar = (int) (t * 5) % 12; e.params.size = (float) std::sin (t * 3); e.params.ring = (float) (.5 + .5 * std::sin (t * 2)); e.params.position = (float) (.5 + .5 * std::sin (t * 5)); e.params.amount = (float) (.5 + .5 * std::cos (t)); if (e.needsBuild (e.wanted())) e.build (e.wanted()); e.process (&L[i], &R[i], 256); }
        for (size_t i = 2; i < L.size(); ++i) { const double s2 = std::abs (L[i] - 2 * L[i - 1] + L[i - 2]); if (i > 4800) jump = std::max (jump, s2); pk = std::max (pk, (double) std::abs (L[i])); }
        check (jump < .012, "largest kink while everything moves", jump); check (pk < 2, "largest peak while everything moves", pk);
    }
    { // odd input: silence, then a burst, then NaN-free
        std::vector<float> L (96000, 0.f), R (96000, 0.f); for (int i = 48000; i < 48100; ++i) L[(size_t) i] = R[(size_t) i] = 1; Engine e; e.prepare (48000); run (e, L, &R, 64); bool fin = true; double q = 0; for (size_t i = 0; i < L.size(); ++i) { fin = fin && std::isfinite (L[i]); if (i < 48000) q = std::max (q, (double) std::abs (L[i])); } check (fin && q == 0, "silence stays silent", q);
    }
    { // your own IR: a delayed, inverted, 44.1 kHz file still lines up
        auto h = bodyIR (bodies()[6], 44100); std::vector<float> f (700, 0.f); for (double v : h) f.push_back ((float) -v); auto o = prepareOwnIR (f, 44100, 48000); Engine e; e.setOwnIR (o); e.params.guitar = kNumBodies; e.prepare (48000); auto s = plucks (48000, 4), L = s, R = s; run (e, L, &R, 256); check (o[0] > .2, "own IR starts at once, upright", o[0]); check (std::abs (db (weighted (L, 48000, 96000) / weighted (s, 48000, 96000))) < 2, "own IR level, dB", db (weighted (L, 48000, 96000) / weighted (s, 48000, 96000)));
    }
    { // Quack and Pick turn the right things down
        std::vector<float> s (48000 * 6); Rng nr (3); for (size_t i = 0; i < s.size(); ++i) s[i] = (float) ((nr() - .5) * std::exp (-(double) (i % 12000) / 2400)); auto energy = [&] (float q, float p) { Engine e; e.params.amount = 0; e.params.pickup = 0; e.params.mix = e.params.width = 0; e.params.match = false; e.params.quack = q; e.params.pick = p; e.prepare (48000); auto L = s, R = s; run (e, L, &R, 256); Biquad b ({ 'b', 1900, 0, .8 }, 48000); double a = 0; for (size_t i = 0; i < L.size(); ++i) { const double v = b.tick (L[i]); if (i > 144000) a += v * v; } return 10 * std::log10 (a); };
        const double z = energy (0, 0), q = energy (1, 0), p = energy (0, 1); check (q - z < -2, "Quack 100%: 1.9 kHz band, dB", q - z); check (p - z < -.3 && p - z > -8, "Pick 100%: 1.9 kHz band, dB", p - z);
    }
    { // CPU
        auto s = plucks (48000, 10), L = s, R = s; Engine e; e.prepare (48000); const auto t = std::chrono::steady_clock::now(); run (e, L, &R, 128); const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t).count(); check (ms < 1500, "ms to process 10 s of stereo", ms);
        const auto u = std::chrono::steady_clock::now(); e.params.guitar = 5; e.build (e.wanted()); check (true, "ms to build a response", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - u).count());
    }
    if (argc > 2)
    {
        FILE* f = fopen (argv[1], "rb"); std::vector<float> s; float v; while (f && fread (&v, 4, 1, f) == 1) s.push_back (v); if (f) fclose (f);
        for (int g = 0; g < kNumBodies; ++g) { Engine e; e.params.guitar = g; e.prepare (48000); auto L = s, R = s; run (e, L, &R, 256); wav (std::string (argv[2]) + "/" + bodies()[(size_t) g].name + ".wav", L, R, 48000); }
    }
    printf ("%d failed\n", fails); return fails;
}
