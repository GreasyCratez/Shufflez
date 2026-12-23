// Shufflez DSP tests: the core effect measured on the engine, then the Lab set's common tests on the real plugin.
// Build and run: python tools/run_tests.py
#include "../src/Shufflez.cpp"
#include "gc_stress.h"
#include "lab_test.h"

using shf::Engine;

namespace {

struct Run
{
    Engine e;
    float v[Engine::kNum];
    std::vector<float> oL, oR;
    Run() { for (int i = 0; i < Engine::kNum; ++i) v[i] = Engine::kDesc[i].def; e.prepare(48000.0f); }
    template <class F> void go(int frames, F in)
    {
        float iL[lab::kChunk], iR[lab::kChunk], wL[lab::kChunk], wR[lab::kChunk];
        for (int pos = 0; pos < frames; pos += lab::kChunk)
        {
            const int n = std::min(lab::kChunk, frames - pos);
            for (int i = 0; i < n; ++i) iL[i] = iR[i] = in((int)oL.size() + i);
            e.process(v, iL, iR, wL, wR, n);
            oL.insert(oL.end(), wL, wL + n); oR.insert(oR.end(), wR, wR + n);
        }
    }
};

float sine(int i, double hz) { return 0.5f * (float)std::sin(6.283185307 * hz * i / 48000.0); }

double crossingsHz(const std::vector<float>& a, size_t from, size_t to)
{
    int c = 0;
    for (size_t i = from + 1; i < to; ++i) c += (a[i - 1] < 0.0f && a[i] >= 0.0f) ? 1 : 0;
    return c * 48000.0 / (double)(to - from);
}

}  // namespace

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    using namespace shf;
    {   // splices add up to one: no pitch, no delay -> the input again, five samples late, at every Envelope setting
        for (float env : { 0.0f, 35.0f, 100.0f })
        {
            Run r;
            r.v[kDelay] = 0; r.v[kStereo] = 0; r.v[kEnvelope] = env; r.v[kFragment] = 80;
            r.go(48000, [](int i) { return sine(i, 330.0); });
            float worst = 0.0f;
            for (size_t i = 9600; i < r.oL.size(); ++i) worst = std::max(worst, std::fabs(r.oL[i] - sine((int)i - 5, 330.0)));
            LAB_CHECK(worst < 0.02f, "splice gain: Envelope %.0f, worst error %.4f", (double)env, (double)worst);
            std::printf("  splices at Envelope %3.0f: worst error %.5f\n", (double)env, (double)worst);
        }
    }
    {   // pitch: +12 semitones doubles the frequency, -12 halves it
        for (float st : { 12.0f, -12.0f, 7.0f })
        {
            Run r;
            r.v[kPitchIn] = r.v[kPitchOut] = st; r.v[kFragment] = 200; r.v[kEnvelope] = 100; r.v[kDelay] = 0;
            r.go(96000, [](int i) { return sine(i, 440.0); });
            const double hz = crossingsHz(r.oL, 24000, 96000), want = 440.0 * std::pow(2.0, st / 12.0);
            LAB_CHECK(std::fabs(hz / want - 1.0) < 0.03, "pitch %+.0f st: %.1f Hz, wanted %.1f", (double)st, hz, want);
            std::printf("  pitch %+3.0f st: %.1f Hz (wanted %.1f)\n", (double)st, hz, want);
        }
    }
    {   // Density 0: nothing plays
        Run r;
        r.v[kDensity] = 0;
        r.go(48000, [](int i) { return sine(i, 440.0); });
        LAB_CHECK(lab::test::peakOf(r.oL) == 0.0f, "Density 0 %% is not silent");
    }
    {   // Freeze keeps the memory playing after the input stops; without it the machine falls silent
        for (int frozen = 0; frozen < 2; ++frozen)
        {
            Run r;
            r.v[kDelay] = 1500;
            r.go(96000, [](int i) { return sine(i, 440.0); });
            r.v[kFreeze] = (float)frozen;
            r.go(48000 * 8, [](int) { return 0.0f; });
            const double tail = lab::test::rmsDb(r.oL, r.oL.size() - 48000);
            LAB_CHECK(frozen ? tail > -30.0 : tail < -90.0, "Freeze %s: tail %.1f dB", frozen ? "on" : "off", tail);
            std::printf("  Freeze %s: tail after 8 s %.1f dB\n", frozen ? "on " : "off", tail);
        }
    }
    {   // full feedback with an octave up stays bounded
        Run r;
        r.v[kFeedback] = 100; r.v[kPitchIn] = r.v[kPitchOut] = 12; r.v[kDelay] = 300;
        r.go(48000 * 20, [](int i) { return i < 48000 * 10 ? 2.0f * sine(i, 220.0) : 0.0f; });
        const float pk = std::max(lab::test::peakOf(r.oL), lab::test::peakOf(r.oR));
        LAB_CHECK(std::isfinite(pk) && pk < 6.0f, "feedback runaway: peak %.2f", (double)pk);
        std::printf("  full feedback, +12 st, full-scale input: peak %.2f\n", (double)pk);
    }
    {   // speed on this computer
        Run r;
        r.v[kFragment] = 2; r.v[kEnvelope] = 100; r.v[kFeedback] = 50; r.v[kRandPitch] = 100;
        const auto t0 = std::chrono::steady_clock::now();
        r.go(48000 * 20, [](int i) { return sine(i, 220.0); });
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("  engine, 2 ms fragments: %.2f %% of one core on this computer\n", s / 20.0 * 100.0);
    }
    return lab::test::common<Engine>() ? 1 : 0;
}
