// lab_test.h - the tests every tool of the GreasyCratez "Lab" set runs on its real plugin, through the VST2 entry point.
//
// THE SAME FILE IN EVERY PLUGIN OF THE SET. The master copy is plugins/Shufflez/tests/lab_test.h.
//
// Use (tests/dsp_test.cpp):
//     #include "../src/<Name>.cpp"
//     #include "gc_stress.h"
//     #include "lab_test.h"
//     int main() { lab::test::Rig<xyz::Engine> rig; ... own measurements ...; return lab::test::common<xyz::Engine>() + own fails; }
//
// common() checks, for every factory program:
//   * Mix 0 % gives back the input sample for sample (in place, the MPC's way, and in separate buffers);
//   * a six-second break (kick, snare noise, a plucked note; peak 0.5) comes out finite, never above full scale, and
//     not silent; the wet level against the input is printed;
//   * Level +6 dB is exactly twice Level 0 dB;
//   * picking one program after another while sound runs (the Glide morph) stays finite and below full scale.
// Rig is for a tool's own measurements: set controls by plain value, render buffers.
//
// SPDX-License-Identifier: MIT
#ifndef LAB_TEST_H
#define LAB_TEST_H

#include "gc_stress.h"
#include "lab_kit.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace lab {
namespace test {

inline int g_fail = 0;
#define LAB_CHECK(cond, ...) do { if (!(cond)) { ++lab::test::g_fail; std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

// A dry test break, mono-compatible but not identical left and right: kick every 0.5 s, noise snare on the off
// beats, a decaying 220 Hz pluck every 0.75 s. Peak about 0.5.
inline void makeBreak(std::vector<float>& l, std::vector<float>& r, double fs, double seconds)
{
    const int n = (int)(fs * seconds);
    l.assign((size_t)n, 0.0f); r.assign((size_t)n, 0.0f);
    gc::stress::Rng rng(12345);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        const double tk = std::fmod(t, 0.5), ts = std::fmod(t + 0.25, 0.5), tp = std::fmod(t, 0.75);
        const double kick = std::sin(6.2831853 * (48.0 * tk + 60.0 * (1.0 - std::exp(-tk * 30.0)) / 30.0)) * std::exp(-tk * 9.0);
        const double snare = rng.b() * std::exp(-ts * 22.0);
        const double pluck = std::sin(6.2831853 * 220.0 * tp) * std::exp(-tp * 5.0);
        l[(size_t)i] = (float)(0.30 * kick + 0.12 * snare + 0.16 * pluck);
        r[(size_t)i] = (float)(0.30 * kick + 0.10 * snare + 0.20 * pluck);
    }
}

inline double rmsDb(const std::vector<float>& a, size_t from)
{
    double s = 0.0;
    for (size_t i = from; i < a.size(); ++i) s += (double)a[i] * a[i];
    return 10.0 * std::log10(s / (double)std::max<size_t>(1, a.size() - from) + 1e-20);
}

template <class Engine>
struct Rig
{
    static constexpr int kN = Engine::kNum;
    gc::stress::Plug p;
    double fs = 48000.0;

    explicit Rig(double sampleRate = 48000.0, int block = 256) : fs(sampleRate) { p.open(sampleRate, block); }
    ~Rig() { p.close(); }

    void program(int k) { p.d(effSetProgram, 0, k); }
    void tool(int i, float plain) { p.e->setParameter(p.e, 1 + i, toNorm(Engine::kDesc[i], plain)); }
    void level(float db) { p.e->setParameter(p.e, 0, (db + 24.0f) / 36.0f); }
    void mix(float pct) { p.e->setParameter(p.e, kN + 1, pct * 0.01f); }
    void glide(float s) { p.e->setParameter(p.e, kN + 2, std::pow(s / 30.0f, kSkewPower)); }
    void wander(float pct) { p.e->setParameter(p.e, kN + 3, pct * 0.01f); }
    void restart() { p.d(effMainsChanged, 0, 0); p.d(effMainsChanged, 0, 1); }      // reset(): memories cleared

    // Renders the whole input; returns false if anything was not finite.
    bool render(const std::vector<float>& inL, const std::vector<float>& inR, std::vector<float>& outL, std::vector<float>& outR,
                bool inPlace = true)
    {
        outL.assign(inL.size(), 0.0f); outR.assign(inL.size(), 0.0f);
        bool ok = true;
        for (size_t pos = 0; pos < inL.size(); pos += (size_t)p.maxBlock)
        {
            const int n = (int)std::min<size_t>((size_t)p.maxBlock, inL.size() - pos);
            const float pk = p.run(n, inPlace, [&](int ch, int i) { return (ch == 0 ? inL : inR)[pos + (size_t)i]; });
            ok = ok && std::isfinite(pk);
            for (int i = 0; i < n; ++i) { outL[pos + (size_t)i] = p.outP[0][i]; outR[pos + (size_t)i] = p.outP[1][i]; }
        }
        return ok;
    }
};

inline float peakOf(const std::vector<float>& a) { float m = 0.0f; for (float x : a) m = std::max(m, std::fabs(x)); return m; }

template <class Engine>
int common()
{
    std::vector<float> inL, inR, oL, oR, o2L, o2R;
    makeBreak(inL, inR, 48000.0, 6.0);
    const double inDb = rmsDb(inL, 0);
    for (int k = 0; k < Engine::kNumProgs; ++k)
    {
        const char* name = Engine::kProgs[k].name;
        for (int inPlace = 0; inPlace < 2; ++inPlace)
        {
            Rig<Engine> rig;
            rig.program(k); rig.mix(0.0f); rig.level(0.0f);
            rig.render(inL, inR, oL, oR, inPlace != 0);
            bool same = true;
            for (size_t i = 0; i < inL.size(); ++i) same = same && oL[i] == inL[i] && oR[i] == inR[i];
            LAB_CHECK(same, "%s: Mix 0 %% is not the input (%s)", name, inPlace ? "in place" : "separate buffers");
        }
        {
            Rig<Engine> rig;
            rig.program(k); rig.mix(100.0f);
            const bool ok = rig.render(inL, inR, oL, oR);
            const float pk = std::max(peakOf(oL), peakOf(oR));
            const double dbL = rmsDb(oL, 48000 * 2), dbR = rmsDb(oR, 48000 * 2);
            LAB_CHECK(ok, "%s: non-finite output", name);
            LAB_CHECK(pk < 1.0f, "%s: peak %.2f from a 0.5 input", name, (double)pk);
            LAB_CHECK(std::max(dbL, dbR) > -60.0, "%s: silent (%.1f dB)", name, std::max(dbL, dbR));
            LAB_CHECK(std::fabs(dbL - dbR) < 9.0, "%s: one-sided (L %.1f dB, R %.1f dB)", name, dbL, dbR);
            std::printf("  %-18s wet %+5.1f dB re input, peak %.2f, L-R %+.1f dB\n", name, 0.5 * (dbL + dbR) - inDb, (double)pk, dbL - dbR);
        }
    }
    {   // Level: exact gain on the dry path
        Rig<Engine> a, b;
        a.mix(0.0f); a.level(0.0f); b.mix(0.0f); b.level(6.0f);
        a.render(inL, inR, oL, oR); b.render(inL, inR, o2L, o2R);
        const float g = dbToGain(6.0f);
        bool ok = true;
        for (size_t i = 0; i < inL.size(); ++i) ok = ok && std::fabs(o2L[i] - oL[i] * g) < 1e-5f;
        LAB_CHECK(ok, "Level +6 dB is not twice Level 0 dB");
    }
    {   // preset picks while sound runs: the morph
        Rig<Engine> rig;
        std::vector<float> l(4800), r(4800);
        float pk = 0.0f;
        bool ok = true;
        size_t at = 0;
        for (int step = 0; step < Engine::kNumProgs * 3; ++step)
        {
            rig.program((step * 5 + 1) % Engine::kNumProgs);
            rig.glide(step % 3 == 0 ? 0.0f : 0.15f);
            for (size_t i = 0; i < l.size(); ++i, at = (at + 1) % inL.size()) { l[i] = inL[at]; r[i] = inR[at]; }
            ok = rig.render(l, r, oL, oR) && ok;
            pk = std::max(pk, std::max(peakOf(oL), peakOf(oR)));
        }
        LAB_CHECK(ok, "preset morph: non-finite output");
        LAB_CHECK(pk < 1.6f, "preset morph: peak %.2f", (double)pk);
        std::printf("  preset morph: peak %.2f\n", (double)pk);
    }
    std::printf(g_fail ? "lab common tests: %d FAILED\n" : "lab common tests: all passed\n", g_fail);
    return g_fail;
}

}  // namespace test
}  // namespace lab

#endif  // LAB_TEST_H
