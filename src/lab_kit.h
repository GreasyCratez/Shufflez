// lab_kit.h - the shared parts of the GreasyCratez "Lab" set (eight sound-design tools in the spirit of the classic
// studio sound-design tools: Bandz, Combz, Swarmz, Orbitz, Frostz, Spiralz, Resonz, Shufflez).
//
// THE SAME FILE IN EVERY PLUGIN OF THE SET. The master copy is plugins/Shufflez/src/lab_kit.h: change it there, copy it
// to the others, compare the hashes, rebuild them all.
//
// Plain C++17, no SDK: an engine header includes only this, so tests can build an engine without the plugin shell.
// What is here: how a tool describes its parameters and programs (Desc, Unit), and small realtime-safe DSP helpers
// (random numbers, a ring buffer with interpolated reads, one-pole filters, a Hann table, pan laws, a soft limiter).
//
// SPDX-License-Identifier: MIT
#ifndef LAB_KIT_H
#define LAB_KIT_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace lab {

// ------------------------------------------------------------------------------------------------- parameters
enum Kind : uint8_t {
    kLin,       // straight line from lo to hi
    kLog,       // logarithmic (frequencies, times); lo must be > 0
    kSkew,      // lo..hi with more travel at the low end (times that start at 0)
    kSwitch,    // Off / On
    kChoice     // a list; hi = number of choices - 1
};
enum Unit : uint8_t { uNone, uPct, uMs, uSec, uHz, uDb, uSemi, uCents, uTimes, uInt, uDeg };

struct Desc
{
    const char* id;                 // permanent once released
    const char* name;               // shown on the MPC, ~10 characters
    float lo, hi, def;
    Kind kind;
    Unit unit;
    bool glide;                     // true: a preset pick morphs it over the Glide time (continuous controls only)
    const char* const* choices;     // kChoice only
};

constexpr float kSkewPower = 0.4f;  // kSkew: plain = lo + (hi - lo) * norm ^ (1 / 0.4)

inline float toNorm(const Desc& d, float v)
{
    v = std::min(std::max(v, std::min(d.lo, d.hi)), std::max(d.lo, d.hi));
    if (d.hi == d.lo) return 0.0f;
    if (d.kind == kLog) return std::log(v / d.lo) / std::log(d.hi / d.lo);
    const float lin = (v - d.lo) / (d.hi - d.lo);
    return d.kind == kSkew ? std::pow(lin, kSkewPower) : lin;
}
inline float toPlain(const Desc& d, float n)
{
    n = std::min(std::max(n, 0.0f), 1.0f);
    if (d.kind == kLog) return d.lo * std::pow(d.hi / d.lo, n);
    if (d.kind == kSkew) return d.lo + (d.hi - d.lo) * std::pow(n, 1.0f / kSkewPower);
    return d.lo + (d.hi - d.lo) * n;
}

// The engine's block: the shell never hands an engine more than this many frames at once, so an engine may keep
// scratch buffers of kChunk on the stack and treat one call as "control rate".
constexpr int kChunk = 32;

// --------------------------------------------------------------------------------------------------- helpers
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float semiToRatio(float st) { return std::pow(2.0f, st * (1.0f / 12.0f)); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

// xorshift32: fast, repeatable, good enough for sound. Every engine owns its own (seeded in reset()).
struct Rng
{
    uint32_t s = 0x9e3779b9u;
    void seed(uint32_t v) { s = v ? v : 1u; }
    uint32_t u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (float)(u() >> 8) * (1.0f / 16777216.0f); }      // 0 .. 1
    float b() { return f() * 2.0f - 1.0f; }                             // -1 .. 1
};

// y += a * (x - y). coef(seconds, rate) gives a for a time constant at the rate it is called.
struct OnePole
{
    float y = 0.0f;
    static float coef(float seconds, float rate) { return seconds <= 0.0f ? 1.0f : 1.0f - std::exp(-1.0f / (seconds * rate)); }
    float run(float x, float a) { y += a * (x - y); return y; }
};

// Soft limiter for feedback paths and outputs: straight below 0.7, never beyond +-1.25. Cheap (no transcendentals).
inline float softLimit(float x)
{
    const float a = std::fabs(x);
    if (a <= 0.7f) return x;
    const float t = std::min((a - 0.7f) * (1.0f / 1.1f), 1.0f);        // 0..1 over 0.7 .. 1.8 in
    const float y = 0.7f + 0.55f * (2.0f * t - t * t);                  // .. 1.25 out, slope 1 at the knee, 0 at the top
    return x < 0.0f ? -y : y;
}

// The same shape for the wet output of every tool (the shell applies it): straight below 0.7, never beyond +-0.98,
// so the mix of a dry signal under full scale and the wet stays under full scale.
inline float softUnity(float x)
{
    const float a = std::fabs(x);
    if (a <= 0.7f) return x;
    const float t = std::min((a - 0.7f) * (1.0f / 0.56f), 1.0f);
    const float y = 0.7f + 0.28f * (2.0f * t - t * t);
    return x < 0.0f ? -y : y;
}

// Equal-power pan: p = -1 (left) .. +1 (right). Fast parabolic approximation, exact at the ends and the middle.
inline void panGains(float p, float& l, float& r)
{
    const float t = clampf(p * 0.5f + 0.5f, 0.0f, 1.0f);
    l = (1.0f - t) * (1.0f + 0.82843f * t);
    r = t * (1.0f + 0.82843f * (1.0f - t));
}

// A Hann window as a table: w(0) = w(1) = 0, w(0.5) = 1.
struct Hann
{
    static constexpr int kSize = 1024;
    float t[kSize + 2];
    Hann() { for (int i = 0; i < kSize + 2; ++i) t[i] = 0.5f - 0.5f * std::cos(kTwoPi * (float)i / (float)kSize); }
    float at(float ph) const                                            // ph 0 .. 1
    {
        const float x = clampf(ph, 0.0f, 1.0f) * (float)kSize;
        const int i = (int)x;
        return t[i] + (t[i + 1] - t[i]) * (x - (float)i);
    }
};
inline const Hann& hann() { static const Hann h; return h; }

// A grain envelope with adjustable edges: flat top, raised-cosine fades of `edge` (0 < edge <= 0.5 of the grain).
inline float grainEnv(float ph, float edge)
{
    if (ph <= 0.0f || ph >= 1.0f) return 0.0f;
    const float e = clampf(edge, 0.002f, 0.5f);
    const float d = std::min(ph, 1.0f - ph);
    return d >= e ? 1.0f : hann().at(0.5f * d / e);
}

// A power-of-two ring buffer. Allocate in prepare() only; write() then read "delay samples ago".
struct Ring
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    void alloc(int minSize) { int n = 1; while (n < minSize) n <<= 1; buf.assign((size_t)n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; }
    int size() const { return mask + 1; }
    void write(float x) { buf[(size_t)w] = x; w = (w + 1) & mask; }
    float tap(int delay) const { return buf[(size_t)((w - 1 - delay) & mask)]; }               // delay 0 = the newest
    float tapLin(float delay) const                                                              // linear
    {
        const int i = (int)delay;
        const float f = delay - (float)i;
        const float a = buf[(size_t)((w - 1 - i) & mask)], b = buf[(size_t)((w - 2 - i) & mask)];
        return a + (b - a) * f;
    }
    float tapCubic(float delay) const                                                            // 4-point Hermite
    {
        const int i = (int)delay;
        const float f = delay - (float)i;
        const float xm = buf[(size_t)((w - i) & mask)], x0 = buf[(size_t)((w - 1 - i) & mask)],
                    x1 = buf[(size_t)((w - 2 - i) & mask)], x2 = buf[(size_t)((w - 3 - i) & mask)];
        const float c = (x1 - xm) * 0.5f, v = x0 - x1, ww = c + v, a = ww + v + (x2 - x0) * 0.5f, b = ww + a;
        return ((a * f - b) * f + c) * f + x0;
    }
    float at(int index) const { return buf[(size_t)(index & mask)]; }                            // absolute position
    float atLin(float pos) const                                                                 // absolute, fractional
    {
        const float fl = std::floor(pos);
        const int i = (int)fl;
        const float f = pos - fl;
        const float a = buf[(size_t)(i & mask)], b = buf[(size_t)((i + 1) & mask)];
        return a + (b - a) * f;
    }
};

}  // namespace lab

#endif  // LAB_KIT_H
