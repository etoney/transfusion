#pragma once
// ============================================================================
//  TRANSFUSION: the twelve modeled guitar bodies
//  Every response here is computed from resonance settings. No recordings are used, so nothing needs a licence.
//  A body is the direct sound plus a decaying ring for each resonance: the air in the soundhole (a0), the two main
//  resonances of the top (t1, t2) and a crowd of small ones above them. No JUCE in this file, so tests can use it alone.
// ============================================================================
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tf
{
constexpr double kPi = 3.14159265358979323846;

struct Eq { char kind; double hz, db, q; };          // 'p' peak, 'l' low shelf, 'h' high shelf, 'c' low cut, 'b' band-pass
struct Mode { double hz, strength, q; };
struct Body { const char* name; const char* tone; const char* note; Mode a0, t1, t2; double dense; std::vector<Eq> eq; uint32_t seed; };
struct Pickup { const char* name; std::vector<Eq> eq; };

constexpr int kNumBodies = 12;

inline const std::vector<Body>& bodies()
{
    static const std::vector<Body> b {
        { "Dreadnought, spruce",   "Balanced", "Strong lows and a clear pick. The all-rounder.",      {  98, 3.0, 14 }, { 190, 2.7, 18 }, { 372, 1.0, 22 }, .62, { { 'p', 550, -3.5, .8 }, { 'h', 5500, 2, .7 } }, 11 },
        { "Dreadnought, mahogany", "Woody",    "Dry and punchy with less sparkle.",                   { 103, 1.9, 12 }, { 201, 2.1, 14 }, { 345, 1.4, 18 }, .55, { { 'p', 700, 2, .8 }, { 'h', 4500, -2.5, .7 } }, 23 },
        { "Slope shoulder",        "Warm",     "Thick low mids that suit hard strumming.",            { 104, 2.1, 11 }, { 184, 2.5, 13 }, { 318, 1.5, 16 }, .50, { { 'p', 260, 3, .8 }, { 'p', 1000, -3.5, .7 }, { 'h', 5000, 2, .7 } }, 37 },
        { "Jumbo",                 "Bright",   "Deep boom, scooped middle, crisp top.",               {  89, 3.0, 16 }, { 168, 2.2, 18 }, { 330,  .8, 22 }, .70, { { 'p', 600, -4, .7 }, { 'h', 5000, 3.5, .7 } }, 41 },
        { "Orchestra",             "Balanced", "Even from string to string. Good for picking.",       { 109, 1.5, 14 }, { 207, 1.5, 18 }, { 402, 1.3, 22 }, .60, { { 'l', 120, -2, .7 }, { 'p', 1400, 3, .7 }, { 'h', 6000, .5, .7 } }, 53 },
        { "Grand auditorium",      "Bright",   "Modern, tight and airy. Cuts through a mix.",         { 101, 1.4, 14 }, { 197, 1.3, 18 }, { 388,  .9, 22 }, .66, { { 'p', 350, -2, .8 }, { 'p', 3500, 2, .8 }, { 'h', 7000, 3.5, .7 } }, 67 },
        { "Parlor",                "Woody",    "Small, boxy and midrange-forward.",                   { 126, 1.5, 11 }, { 242, 2.6, 13 }, { 455, 1.9, 16 }, .60, { { 'l', 130, -4, .7 }, { 'p', 850, 3.5, .8 }, { 'h', 6000, -1, .7 } }, 71 },
        { "Twelve-fret",           "Warm",     "Small body, soft attack, round trebles.",             { 115, 2.2, 13 }, { 214, 2.0, 15 }, { 376, 1.2, 18 }, .50, { { 'p', 420, 2.5, .8 }, { 'p', 2600, -3.5, .6 }, { 'h', 7000, 1, .7 } }, 83 },
        { "All mahogany",          "Dark",     "Smoky, with a rolled-off top end.",                   { 107, 1.9, 11 }, { 193, 2.4, 13 }, { 335, 1.6, 15 }, .45, { { 'p', 800, 3.5, .7 }, { 'h', 3000, -7, .7 } }, 97 },
        { "Jumbo, twelve-string",  "Bright",   "Extra shimmer. Shapes tone only, adds no strings.",   {  92, 1.8, 14 }, { 176, 1.5, 18 }, { 350,  .7, 22 }, .85, { { 'p', 400, -3.5, .7 }, { 'p', 5200, 3, .9 }, { 'h', 8000, 4, .7 } }, 103 },
        { "Classical",             "Dark",     "Mellow and rounded. Tames steel strings.",            {  97, 2.0, 12 }, { 188, 2.6, 13 }, { 298, 1.7, 15 }, .42, { { 'l', 150, 2, .7 }, { 'p', 2200, -4, .6 }, { 'h', 3000, -8, .7 } }, 127 },
        { "Resonator",             "Woody",    "Honky metal cone. Raw and nasty.",                    { 138, 1.0, 10 }, { 280, 1.6, 12 }, { 610, 2.6,  9 }, .95, { { 'l', 160, -6, .7 }, { 'p', 1300, 5, .9 }, { 'h', 6500, -2, .7 } }, 149 },
    };
    return b;
}

// Evens out each pickup before the body is added
inline const std::vector<Pickup>& pickups()
{
    static const std::vector<Pickup> p {
        { "Saddle",     { { 'l', 160, 2, .7 }, { 'p', 1900, -4.5, .6 }, { 'h', 7000, -3, .7 } } },
        { "Soundboard", { { 'p', 220, -3.5, .9 }, { 'p', 1100, -2, .8 }, { 'h', 6000, 1, .7 } } },
        { "Magnetic",   { { 'p', 350, -3, .7 }, { 'p', 3000, 1.5, .7 }, { 'h', 4500, 6, .7 } } },
    };
    return p;
}

struct Rng   // the same small generator the web test page uses, so both make identical bodies
{
    uint32_t s;
    explicit Rng (uint32_t seed) : s (seed) {}
    double operator()()
    {
        s += 0x6D2B79F5u;
        uint32_t t = (s ^ (s >> 15)) * (1u | s);
        t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    Biquad() = default;
    Biquad (const Eq& e, double fs) { set (e, fs); }
    void set (const Eq& e, double fs)                 // Audio EQ Cookbook
    {
        const double w = 2 * kPi * std::min (e.hz, fs * .45) / fs, c = std::cos (w), al = std::sin (w) / (2 * e.q);
        auto put = [this] (double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; };
        if (e.kind == 'c') return put ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
        if (e.kind == 'b') return put (al, 0, -al, 1 + al, -2 * c, 1 - al);
        const double A = std::pow (10.0, e.db / 40);
        if (e.kind == 'p') return put (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
        const double r = 2 * std::sqrt (A) * al, g = e.kind == 'l' ? 1 : -1;
        put (A * ((A + 1) - g * (A - 1) * c + r), g * 2 * A * ((A - 1) - g * (A + 1) * c), A * ((A + 1) - g * (A - 1) * c - r),
             (A + 1) + g * (A - 1) * c + r, -g * 2 * ((A - 1) + g * (A + 1) * c), (A + 1) + g * (A - 1) * c - r);
    }
    void reset() { z1 = z2 = 0; }
    float tick (float x) { const double o = b0 * x + z1; z1 = b1 * x - a1 * o + z2; z2 = b2 * x - a2 * o; return (float) o; }
    void run (std::vector<double>& x) const
    {
        double p = 0, q = 0;
        for (auto& s : x) { const double v = s, o = b0 * v + p; p = b1 * v - a1 * o + q; q = b2 * v - a2 * o; s = o; }
    }
    double power (double w) const                     // |H|^2 at an angular frequency
    {
        const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = b1 * s1 + b2 * s2, dr = 1 + a1 * c1 + a2 * c2, di = a1 * s1 + a2 * s2;
        return (nr * nr + ni * ni) / (dr * dr + di * di);
    }
};

inline int irLength (double fs) { return fs <= 50000 ? 8192 : fs <= 100000 ? 16384 : 32768; }   // about 0.17 s

inline void unitEnergy (std::vector<double>& h) { double e = 0; for (double v : h) e += v * v; if (e > 0) { e = 1 / std::sqrt (e); for (auto& v : h) v *= e; } }

// size: -1 (small) .. +1 (big), 0 = as designed.  ring: 0 (dry) .. 1 (long), 0.5 = as designed.  hole: soundhole boost, 1 = as designed
inline std::vector<double> bodyIR (const Body& b, double fs, double size = 0, double ring = .5, double hole = 1)
{
    const int n = irLength (fs);
    std::vector<double> h ((size_t) n, 0.0);
    h[0] = 1;
    Rng rand (b.seed);
    const double fk = std::pow (2.0, -.4 * size), qk = std::pow (2.0, (ring - .5) * 2.6);
    auto add = [&] (double f, double g, double Q)
    {
        f *= fk; Q *= qk;
        if (f > fs * .45) return;
        const double w = 2 * kPi * f / fs, r = std::exp (-w / (2 * Q)), c = 2 * r * std::cos (w), a = g * w / Q, rr = r * r;
        double y1 = 0, y2 = 0;
        for (int i = 0; i < n; ++i) { const double y = i == 1 ? r * std::sin (w) : c * y1 - rr * y2; h[(size_t) i] += a * y; y2 = y1; y1 = y; }
    };
    add (b.a0.hz, b.a0.strength * hole, b.a0.q);
    add (b.t1.hz, b.t1.strength, b.t1.q);
    add (b.t2.hz, b.t2.strength, b.t2.q);
    for (double f = b.t2.hz * 1.25; f < 9000;)
    {
        const double fall = std::pow (std::min (1.0, 1500 / f), .35);
        const double g = 1.45 * b.dense * fall * (.45 + .9 * rand()) * (rand() < .5 ? -1 : 1);   // left to right, like the page
        add (f, g, 30 + 24 * rand());
        f += (42 + f * .035) * (.5 + rand());
    }
    Biquad ({ 'c', 65, 0, .7 }, fs).run (h);
    for (auto& e : b.eq) Biquad (e, fs).run (h);
    const int fade = n / 8;
    for (int i = 0; i < fade; ++i) h[(size_t) (n - 1 - i)] *= .5 - .5 * std::cos (kPi * i / fade);
    unitEnergy (h);
    return h;
}
} // namespace tf
