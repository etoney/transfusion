#pragma once
// ============================================================================
//  TRANSFUSION engine: pickup signal in, acoustic guitar out. No JUCE here, no added latency.
//    1. Quack  pulls down the 1.9 kHz piezo bark, only while it jumps out
//    2. Pick   softens the front of each note above 1.2 kHz
//    3. Body   convolves with the chosen guitar (pickup correction, Mic Position and Air are baked into that response)
//    4. Room   a short stereo room, plus Width (a side signal that cancels in mono, so mono mixes stay intact)
//    5. Level Match, Output
//  Responses are built off the audio thread and crossfaded in. While a DAW is bouncing they are built in line instead, so
//  a bounce with automation comes out the same every time.
// ============================================================================
#include "Bodies.h"
#include "Convolver.h"
#include <memory>

namespace tf
{
struct Params
{
    int guitar = 0, pickup = 0;                                          // guitar kNumBodies = your own IR
    float quack = .5f, pick = .25f;                                      // 0..1
    float amount = .8f, size = 0, ring = .5f;                            // size -1..1
    float position = .35f, air = 0;                                      // air in dB
    float mix = .15f, width = .4f, outDb = 0;
    bool match = true, raw = false;
};

// Everything that shapes the convolution response. When this changes, a new one is built.
struct Shape
{
    int guitar = -1, pickup = 0, user = 0; float amount = 0, size = 0, ring = 0, position = 0, air = 0;
    static Shape from (const Params& p, int userVersion)
    {
        auto q = [] (float v, float step) { return std::round (v / step) * step; };
        const bool own = p.guitar >= kNumBodies;                         // Size and Ring belong to the modeled guitars
        return { p.guitar, p.pickup, own ? userVersion : 0, q (p.amount, .005f), own ? 0 : q (p.size, .01f), own ? .5f : q (p.ring, .01f), q (p.position, .01f), q (p.air, .1f) };
    }
    bool operator== (const Shape& o) const
    { return guitar == o.guitar && pickup == o.pickup && user == o.user && amount == o.amount && size == o.size && ring == o.ring && position == o.position && air == o.air; }
};

// The average spectrum of a direct pickup track in dB, 65 points from 60 Hz to 14 kHz, tilted 4.5 dB an octave:
// the starting point for Level Match before it has heard you play
inline double typicalPickup (double hz)
{
    static const int8_t t[65] = { -66,-63,-60,-52,-36,-35,-40,-38,-31,-28,-30,-34,-25,-23,-21,-23,-21,-18,-17,-22,-13,-15,-15,-13,-12,-10,-11,-13,-11,-13,-9,-9,-10,
                                  -5,-6,-6,-4,-3,-3,-1,-3,0,-1,-2,-2,-1,-3,-4,-6,-5,-6,-6,-7,-6,-7,-8,-7,-8,-8,-8,-9,-8,-9,-9,-9 };
    if (hz < 60 || hz > 14000) return 0;
    const double x = 64 * std::log (hz / 60) / std::log (14000.0 / 60); const int i = std::min (63, (int) x); const double f = x - i;
    return std::pow (10.0, (t[i] * (1 - f) + t[i + 1] * f - 4.5 * std::log2 (hz / 1000)) / 10);
}

inline std::vector<double> chainIR (const Shape& s, const std::vector<double>& own, double fs)
{
    const double t = s.position - .35;                                   // 0 = over the soundhole, 1 = up by the neck, .35 = as modeled
    std::vector<double> h;
    if (s.guitar < kNumBodies) h = bodyIR (bodies()[(size_t) std::max (0, s.guitar)], fs, s.size, s.ring, t < 0 ? 1 - t * 1.2 : 1 - t * .7);
    else { h = own; h.resize ((size_t) irLength (fs), 0.0); if (own.empty()) h[0] = 1; }
    for (auto& v : h) v *= s.amount;
    h[0] += 1 - s.amount;
    for (auto& e : pickups()[(size_t) std::clamp (s.pickup, 0, (int) pickups().size() - 1)].eq) Biquad (e, fs).run (h);
    if (std::abs (t) > .004)
    {
        Biquad ({ 'l', 170, t < 0 ? -t / .35 * 4 : -t / .65 * 4, .7 }, fs).run (h);
        Biquad ({ 'p', 3200, t < 0 ? t / .35 * 1.5 : t / .65 * 2.5, .7 }, fs).run (h);
    }
    if (std::abs (s.air) > .04f) Biquad ({ 'h', 9000, s.air, .6 }, fs).run (h);
    return h;
}

// How much to scale a response so a typical pickup track keeps its loudness (BS.1770 style weighting)
inline double matchGain (const std::vector<double>& h, double fs)
{
    const int n = (int) h.size(); Fft fft; fft.prepare (n);
    std::vector<float> re (h.begin(), h.end()), im ((size_t) n, 0.f); fft.run (re.data(), im.data(), false);
    const Biquad k1 ({ 'h', 1680, 4, .707 }, fs), k2 ({ 'c', 38, 0, .5 }, fs);
    double a = 0, b = 0;
    for (int i = 1; i < n / 2; ++i)
    {
        const double hz = i * fs / n, s = typicalPickup (hz); if (s <= 0) continue;
        const double w = 2 * kPi * hz / fs, k = s * k1.power (w) * k2.power (w);
        a += k; b += k * (re[(size_t) i] * (double) re[(size_t) i] + im[(size_t) i] * (double) im[(size_t) i]);
    }
    return b > 0 ? std::sqrt (a / b) : 1;
}

// Turns any loaded recording into a usable response: starts at its attack, mono, fixed length, faded, unit energy
inline std::vector<double> prepareOwnIR (const std::vector<float>& x, double srcRate, double fs)
{
    if (x.empty() || srcRate <= 0) return {};
    float peak = 0; for (float v : x) peak = std::max (peak, std::abs (v));
    if (peak < 1.0e-6f) return {};
    size_t start = 0; while (std::abs (x[start]) < peak * .1f) ++start;
    const int n = irLength (fs); std::vector<double> h ((size_t) n, 0.0);
    const double step = srcRate / fs;
    if (std::abs (step - 1) < 1.0e-9) { for (int i = 0; i < n && start + (size_t) i < x.size(); ++i) h[(size_t) i] = x[start + (size_t) i]; }
    else
    {
        const double cut = std::min (1.0, 1 / step) * .97;               // windowed sinc
        for (int i = 0; i < n; ++i)
        {
            const double at = (double) start + i * step; const int c = (int) at; double y = 0;
            const int half = (int) std::ceil (24 / cut);
            for (int k = c - half; k <= c + half; ++k)
            {
                if (k < (int) start || k >= (int) x.size()) continue;
                const double d = at - k, z = kPi * d * cut, win = .5 + .5 * std::cos (kPi * d / (half + 1));
                y += x[(size_t) k] * cut * (std::abs (z) < 1.0e-9 ? 1 : std::sin (z) / z) * win;
            }
            h[(size_t) i] = y;
        }
    }
    const int fade = n / 8; for (int i = 0; i < fade; ++i) h[(size_t) (n - 1 - i)] *= .5 - .5 * std::cos (kPi * i / fade);
    if (h[0] < 0 && std::abs (h[0]) > .3 * peak) for (auto& v : h) v = -v;   // upright, so Amount blends instead of cancelling
    unitEnergy (h);
    return h;
}

inline std::vector<double> roomIR (double fs, int side)                  // unit energy, silent for the first 6 ms
{
    const int n = (int) (.45 * fs); std::vector<double> h ((size_t) n, 0.0); Rng r (900u + (uint32_t) side);
    for (int i = (int) (.012 * fs); i < n; ++i) h[(size_t) i] = (r() * 2 - 1) * std::exp (-i / (.085 * fs)) * .35;
    for (int k = 0; k < 7; ++k) { const int at = (int) ((.006 + .034 * r()) * fs); h[(size_t) at] += (r() < .5 ? -1 : 1) * (1.6 - k * .15); }
    Biquad ({ 'c', 180, 0, .7 }, fs).run (h); Biquad ({ 'h', 4000, -7, .7 }, fs).run (h);
    unitEnergy (h); return h;
}

// The last stretch of a signal, for the analyzers: written by the audio thread, read by the window
struct Tap
{
    static constexpr int kSize = 16384; std::vector<std::atomic<float>> buf = std::vector<std::atomic<float>> ((size_t) kSize); std::atomic<uint32_t> pos { 0 };
    void push (float v) { const auto p = pos.load (std::memory_order_relaxed); buf[p % kSize].store (v, std::memory_order_relaxed); pos.store (p + 1, std::memory_order_release); }
    void read (float* out, int n) const { const auto p = pos.load (std::memory_order_acquire); for (int i = 0; i < n; ++i) out[i] = buf[(p - (uint32_t) n + (uint32_t) i) % kSize].load (std::memory_order_relaxed); }
};

class Engine
{
public:
    static constexpr int kBlock = 64;
    Params params;                                                       // set by the audio thread before process()
    Tap before, after;

    void prepare (double sampleRate)
    {
        fs = sampleRate; const int len = irLength (fs);
        for (auto& k : slots) k.allocate (kBlock, len);
        fft.prepare (2 * kBlock);
        for (int c = 0; c < 2; ++c) { body[c].prepare (kBlock, len, true); tailCur[c].prepare (kBlock); tailNext[c].prepare (kBlock); }
        roomBlock = fs < 43000 ? 64 : 256;
        const int rl = (int) (.45 * fs) - roomBlock; Fft rf; rf.prepare (2 * roomBlock);
        for (int s = 0; s < 2; ++s) { auto h = roomIR (fs, s); roomKernel[s].allocate (roomBlock, rl); roomKernel[s].set (h.data() + roomBlock, rl, rf); roomTail[s].prepare (roomBlock); }
        room.prepare (roomBlock, rl, false);
        for (int c = 0; c < 2; ++c) { quackBand[c].set ({ 'b', 1900, 0, .8 }, fs); pickHigh[c].set ({ 'c', 1200, 0, .6 }, fs); quackBand[c].reset(); pickHigh[c].reset(); }
        for (auto* k : { &kIn, &kOut }) { k[0][0].set ({ 'h', 1680, 4, .707 }, fs); k[0][1].set ({ 'c', 38, 0, .5 }, fs); k[0][0].reset(); k[0][1].reset(); }
        sideCut.set ({ 'c', 250, 0, .7 }, fs); sideCut.reset();
        Rng r (4711); sideLine.assign ((size_t) (.016 * fs) + 2, 0.f); sideAt = 0;
        for (int i = 0; i < kSideTaps; ++i) { sideDelay[i] = 1 + (int) ((.0008 + .0125 * (i + r()) / kSideTaps) * fs); sideGain[i] = (float) ((r() < .5 ? -1 : 1) * std::exp (-i * .16) * .55); }
        auto coef = [this] (double sec) { return (float) std::exp (-1 / (sec * fs)); };
        cAtk = coef (.002); cRel = coef (.07); cFastA = coef (.0004); cFastR = coef (.03); cSlowA = coef (.018); cSlowR = coef (.03); cSmooth = 1 - coef (.015);
        env = fast = slow = 0; thr = 0; thrSeen = 0; fadeStep = (float) (kBlock / (.03 * fs)); fade = 0;
        cur.store (0); next.store (-1); pending.store (-1);
        shapeBuilt = Shape::from (params, userVersion.load()); fill (0, shapeBuilt);
        snap();
        if (restore.exchange (false) || learned) takeLearned(); else { eIn = eOut = heard = 0; startCorr = corr = 1; prior = 1; }
    }

    // ---- building responses. Call from one background thread at a time (or in line while bouncing).
    bool needsBuild (const Shape& want) const { return ! (want == shapeBuilt); }
    bool build (const Shape& want)                                       // false: still busy with the last one, try again soon
    {
        if (pending.load (std::memory_order_acquire) >= 0) return false;
        const int c = cur.load(), n = next.load(); int s = 0; while (s == c || s == n) ++s;
        fill (s, want); shapeBuilt = want;
        pending.store (s, std::memory_order_release);
        return true;
    }
    Shape wanted() const { return Shape::from (params, userVersion.load()); }
    Shape shapeOf (const Params& p) const { return Shape::from (p, userVersion.load()); }
    void setOwnIR (std::vector<double> h) { own = std::move (h); ++userVersion; }   // same thread as build()
    double rate() const { return fs; }

    // ---- Level Match learns your guitar as you play; saved with the song so a bounce starts right
    float getLearned() const { return learnedDb.load(); }
    void setLearned (float db) { learnedDb.store (std::clamp (db, -9.f, 9.f)); restore.store (true); }   // any thread

    void process (float* L, float* R, int n)                             // R may be null (mono)
    {
        if (restore.exchange (false)) takeLearned();
        const auto& p = params;
        const float tQuack = p.quack, tPick = p.pick, tSend = p.mix * .7f, tWidth = R ? p.width : 0, tOut = std::pow (10.f, p.outDb / 20), tRaw = p.raw ? 1.f : 0.f, tMatch = p.match ? 1.f : 0.f;
        for (int i = 0; i < n; ++i)
        {
            auto go = [this] (float& v, float t) { v += (t - v) * cSmooth; };
            go (sQuack, tQuack); go (sPick, tPick); go (sSend, tSend); go (sWidth, tWidth); go (sOut, tOut); go (sRaw, tRaw); go (sMatch, tMatch);
            const float inL = L[i], inR = R ? R[i] : inL, dry = .5f * (inL + inR);
            float x[2] = { inL, inR };

            // Quack: the threshold follows the usual strength of the band (its 40th percentile), so it works at any level
            const float b0 = quackBand[0].tick (x[0]), b1 = R ? quackBand[1].tick (x[1]) : b0, a = std::max (std::abs (b0), std::abs (b1));
            env = a > env ? cAtk * env + (1 - cAtk) * a : cRel * env + (1 - cRel) * a;
            if (env > 1.0e-4f)
            {
                if (thrSeen < .4f) thr = std::max (thr, env * .45f);           // the first notes set a sensible start
                const float rateDb = thrSeen < 3 ? 30.f : 5.f; thrSeen += 1 / (float) fs;   // dB a second, quick at first
                thr *= 1 + (env > thr ? .4f : -.6f) * rateDb * .115f / (float) fs * 2;
            }
            float g = 1;
            if (sQuack > .001f && thr > 0 && env > thr) g = std::max (std::pow (10.f, -.7f * sQuack), std::pow (thr / env, .9f * sQuack));
            x[0] -= (1 - g) * b0; x[1] -= (1 - g) * b1;

            // Pick: compares a fast and a slow envelope; the difference is the attack
            const float h0 = pickHigh[0].tick (x[0]), h1 = R ? pickHigh[1].tick (x[1]) : h0, ha = std::max (std::abs (h0), std::abs (h1));
            fast = ha > fast ? cFastA * fast + (1 - cFastA) * ha : cFastR * fast + (1 - cFastR) * ha;
            slow = ha > slow ? cSlowA * slow + (1 - cSlowA) * ha : cSlowR * slow + (1 - cSlowR) * ha;
            if (sPick > .001f && fast > slow + 1.0e-6f)
            {
                const float pg = 1 - std::max (.32f, std::pow ((slow + 1.0e-5f) / (fast + 1.0e-5f), .8f)); 
                x[0] -= pg * sPick * h0; x[1] -= pg * sPick * h1;
            }

            // Body
            const Kernel& kc = slots[cur.load (std::memory_order_relaxed)]; const int nx = next.load (std::memory_order_relaxed);
            const float f = nx >= 0 ? std::min (1.f, fade + fadeStep * (float) body[0].position() / kBlock) : 0;
            float wet[2], gm = kc.gain;
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                body[c].push (x[c]);
                wet[c] = body[c].read (kc, tailCur[c]);
                if (nx >= 0) wet[c] = wet[c] * (1 - f) + f * body[c].read (slots[nx], tailNext[c]);
            }
            if (nx >= 0) gm += f * (slots[nx].gain - gm);
            if (! R) wet[1] = wet[0];
            for (int c = 0; c < (R ? 2 : 1); ++c) if (body[c].advance() && c == (R ? 1 : 0)) blockDone (R != nullptr);

            // Room and Width
            const float mono = .5f * (wet[0] + wet[1]);
            const float rl = room.read (roomKernel[0], roomTail[0]), rr = room.read (roomKernel[1], roomTail[1]);
            room.push (mono); if (room.advance()) { room.makeTail (roomKernel[0], roomTail[0]); room.makeTail (roomKernel[1], roomTail[1]); }
            const float rs = sWidth < .4f ? sWidth / .4f : 1 + (sWidth - .4f) / .6f, rm = .5f * (rl + rr), rd = .5f * (rl - rr) * rs, norm = 1 / std::sqrt (1 + sSend * sSend);
            sideLine[(size_t) sideAt] = sideCut.tick (mono); float side = 0; const int sl = (int) sideLine.size();
            for (int k = 0; k < kSideTaps; ++k) { int at = sideAt - sideDelay[k]; if (at < 0) at += sl; side += sideGain[k] * sideLine[(size_t) at]; }
            if (++sideAt == sl) sideAt = 0;
            side *= sWidth * .6f;
            float y[2] = { (wet[0] + sSend * (rm + rd) + side) * norm, (wet[1] + sSend * (rm - rd) - side) * norm };
            if (! R) y[0] = (wet[0] + sSend * rm) * norm;

            // Level Match: the known change of this response, times what it has learned from your playing
            const float mid = R ? .5f * (y[0] + y[1]) : y[0];
            learn (dry, mid * gm);
            const float lv = (1 + sMatch * (gm * corr - 1)) * sOut;
            const float oL = y[0] * lv * (1 - sRaw) + inL * sRaw, oR = y[1] * lv * (1 - sRaw) + inR * sRaw;
            L[i] = oL; if (R) R[i] = oR;
            before.push (dry); after.push (R ? .5f * (oL + oR) : oL);
        }
    }

private:
    void takeLearned() { corr = std::pow (10.f, learnedDb.load() / 20); startCorr = corr; prior = 20; learned = true; eIn = eOut = heard = 0; }
    void snap() { sQuack = params.quack; sPick = params.pick; sSend = params.mix * .7f; sWidth = params.width; sOut = std::pow (10.f, params.outDb / 20); sRaw = params.raw; sMatch = params.match; }
    void fill (int slot, const Shape& s) { const auto h = chainIR (s, own, fs); slots[slot].set (h.data(), (int) h.size(), fft); slots[slot].gain = (float) matchGain (h, fs); }

    void blockDone (bool stereo)
    {
        if (next.load() >= 0) { fade += fadeStep; if (fade >= 1) { cur.store (next.load()); next.store (-1); fade = 0; } }
        else if (const int s = pending.load (std::memory_order_acquire); s >= 0) { next.store (s); fade = 0; pending.store (-1, std::memory_order_release); }
        const int nx = next.load();
        for (int c = 0; c < (stereo ? 2 : 1); ++c) { body[c].makeTail (slots[cur.load()], tailCur[c]); if (nx >= 0) body[c].makeTail (slots[nx], tailNext[c]); }
    }

    void learn (float in, float out)
    {
        const double a = kIn[1].tick (kIn[0].tick (in)), b = kOut[1].tick (kOut[0].tick (out));
        const double pw = a * a; gate += (pw - gate) * .0005;
        if (gate > 1.0e-7)                                                // only while you are playing
        {
            heard += 1 / fs;
            const double k = 1 / ((std::min (heard, 20.0) + .02) * fs);   // the average of everything so far, then of the last 20 s
            eIn += (pw - eIn) * k; eOut += (b * b - eOut) * k;
        }
        if (++learnCount >= 64)
        {
            learnCount = 0;
            if (eOut > 1.0e-12 && eIn > 1.0e-12)
            {
                const double w = prior / heard;                           // what it knew before counts for a while
                const float t = std::clamp ((float) std::sqrt (eIn * (1 + w) / (eOut + w * eIn / (startCorr * startCorr))), .355f, 2.8f);
                corr += (t - corr) * std::min (1.f, 64.f / (.25f * (float) fs)); learnedDb.store (20 * std::log10 (corr)); learned = true;
            }
        }
    }

    double fs = 48000; Fft fft;
    Kernel slots[3]; std::atomic<int> cur { 0 }, next { -1 }, pending { -1 }; float fade = 0, fadeStep = .05f;
    Shape shapeBuilt; std::vector<double> own; std::atomic<int> userVersion { 0 };
    Convolver body[2]; Convolver::Tail tailCur[2], tailNext[2];
    int roomBlock = 256; Convolver room; Kernel roomKernel[2]; Convolver::Tail roomTail[2];
    Biquad quackBand[2], pickHigh[2], kIn[2], kOut[2], sideCut;
    static constexpr int kSideTaps = 12; std::vector<float> sideLine; int sideAt = 0, sideDelay[kSideTaps] {}; float sideGain[kSideTaps] {};
    float cAtk = 0, cRel = 0, cFastA = 0, cFastR = 0, cSlowA = 0, cSlowR = 0, cSmooth = 0, env = 0, fast = 0, slow = 0, thr = 0, thrSeen = 0;
    float sQuack = 0, sPick = 0, sSend = 0, sWidth = 0, sOut = 1, sRaw = 0, sMatch = 1, corr = 1;
    double eIn = 0, eOut = 0, gate = 0, heard = 0, prior = 1, startCorr = 1; int learnCount = 0; bool learned = false; std::atomic<float> learnedDb { 0 }; std::atomic<bool> restore { false };
};
} // namespace tf
