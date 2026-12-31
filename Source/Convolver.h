#pragma once
// Partitioned convolution with no added latency: the first block of the response runs as a plain FIR, the rest through
// short FFTs. Kernels can be swapped while playing; the two are crossfaded. No allocation after prepare().
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace tf
{
struct Fft
{
    int n = 0; std::vector<float> c, s; std::vector<int> rev;
    void prepare (int size)
    {
        n = size; c.resize ((size_t) n / 2); s.resize ((size_t) n / 2); rev.resize ((size_t) n);
        for (int i = 0; i < n / 2; ++i) { c[(size_t) i] = (float) std::cos (2 * 3.14159265358979323846 * i / n); s[(size_t) i] = (float) -std::sin (2 * 3.14159265358979323846 * i / n); }
        for (int i = 0, j = 0; i < n; ++i) { rev[(size_t) i] = j; int b = n >> 1; for (; b && (j & b); b >>= 1) j ^= b; j |= b; }
    }
    void run (float* re, float* im, bool inverse) const
    {
        for (int i = 0; i < n; ++i) if (const int j = rev[(size_t) i]; i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int h = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < h; ++k)
                {
                    const float wr = c[(size_t) (k * step)], wi = inverse ? -s[(size_t) (k * step)] : s[(size_t) (k * step)];
                    const int p = i + k, q = p + h;
                    const float xr = re[q] * wr - im[q] * wi, xi = re[q] * wi + im[q] * wr;
                    re[q] = re[p] - xr; im[q] = im[p] - xi; re[p] += xr; im[p] += xi;
                }
        }
        if (inverse) { const float g = 1.0f / (float) n; for (int i = 0; i < n; ++i) { re[i] *= g; im[i] *= g; } }
    }
};

// One response, cut into partitions of B samples and transformed
struct Kernel
{
    int B = 0, parts = 0; std::vector<float> head, re, im;    // head = first B samples; re/im = parts * (B + 1) bins
    float gain = 1;                                            // loudness make-up that goes with this response
    void allocate (int block, int maxLen) { B = block; parts = (maxLen + B - 1) / B; head.assign ((size_t) B, 0); re.assign ((size_t) (parts * (B + 1)), 0); im = re; }
    void set (const double* h, int len, const Fft& fft)
    {
        std::vector<float> r ((size_t) (2 * B)), i ((size_t) (2 * B));
        for (int k = 0; k < B; ++k) head[(size_t) k] = k < len ? (float) h[k] : 0;
        for (int p = 0; p < parts; ++p)
        {
            for (int k = 0; k < 2 * B; ++k) { const int at = p * B + k; r[(size_t) k] = k < B && at < len ? (float) h[at] : 0; i[(size_t) k] = 0; }
            fft.run (r.data(), i.data(), false);
            std::memcpy (&re[(size_t) (p * (B + 1))], r.data(), sizeof (float) * (size_t) (B + 1));
            std::memcpy (&im[(size_t) (p * (B + 1))], i.data(), sizeof (float) * (size_t) (B + 1));
        }
    }
};

// One channel of input history. direct = true: no latency. direct = false: B samples late (for the room, whose
// response starts later than that anyway).
class Convolver
{
public:
    void prepare (int block, int maxLen, bool withHead)
    {
        B = block; direct = withHead; parts = (maxLen + B - 1) / B; fft.prepare (2 * B);
        xr.assign ((size_t) (parts * (B + 1)), 0); xi = xr; in.assign ((size_t) (2 * B), 0);
        tr.assign ((size_t) (2 * B), 0); ti = tr; fill = 0; at = 0;
    }
    void reset() { std::fill (xr.begin(), xr.end(), 0.f); std::fill (xi.begin(), xi.end(), 0.f); std::fill (in.begin(), in.end(), 0.f); fill = 0; at = 0; }

    // Tail: what the FFT partitions add to the next B samples, one buffer for each kernel in use
    struct Tail { std::vector<float> out; void prepare (int b) { out.assign ((size_t) b, 0); } };

    int position() const { return fill; }
    void push (float x) { in[(size_t) (B + fill)] = x; }
    float read (const Kernel& k, const Tail& t) const           // after push, before advance
    {
        float y = t.out[(size_t) fill];
        if (direct) { const float* p = &in[(size_t) (B + fill)]; const float* h = k.head.data(); for (int i = 0; i < B; ++i) y += h[i] * p[-i]; }
        return y;
    }
    bool advance()                                              // true: a block is full, call makeTail for each kernel
    {
        if (++fill < B) return false;
        fill = 0;
        std::memcpy (tr.data(), in.data(), sizeof (float) * (size_t) (2 * B)); std::fill (ti.begin(), ti.end(), 0.f);
        fft.run (tr.data(), ti.data(), false);
        at = (at + parts - 1) % parts;
        std::memcpy (&xr[(size_t) (at * (B + 1))], tr.data(), sizeof (float) * (size_t) (B + 1));
        std::memcpy (&xi[(size_t) (at * (B + 1))], ti.data(), sizeof (float) * (size_t) (B + 1));
        std::memcpy (in.data(), &in[(size_t) B], sizeof (float) * (size_t) B);
        return true;
    }
    void makeTail (const Kernel& k, Tail& t)
    {
        std::fill (tr.begin(), tr.end(), 0.f); std::fill (ti.begin(), ti.end(), 0.f);
        const int n = B + 1, first = direct ? 1 : 0;            // partition 0 is the head when it runs directly
        for (int p = first; p < k.parts; ++p)
        {
            const int slot = (at + p - first) % parts;
            const float* a = &xr[(size_t) (slot * n)]; const float* b = &xi[(size_t) (slot * n)];
            const float* c = &k.re[(size_t) (p * n)];  const float* d = &k.im[(size_t) (p * n)];
            float* r = tr.data(); float* i = ti.data();
            for (int j = 0; j < n; ++j) { r[j] += a[j] * c[j] - b[j] * d[j]; i[j] += a[j] * d[j] + b[j] * c[j]; }
        }
        for (int j = 1; j < B; ++j) { tr[(size_t) (2 * B - j)] = tr[(size_t) j]; ti[(size_t) (2 * B - j)] = -ti[(size_t) j]; }
        fft.run (tr.data(), ti.data(), true);
        std::memcpy (t.out.data(), &tr[(size_t) B], sizeof (float) * (size_t) B);
    }
    const Fft& transform() const { return fft; }

private:
    int B = 64, parts = 0, fill = 0, at = 0; bool direct = true;
    Fft fft; std::vector<float> xr, xi, in, tr, ti;
};
} // namespace tf
