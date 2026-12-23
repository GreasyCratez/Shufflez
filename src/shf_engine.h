// shf_engine.h - Shufflez: the sound, the parameter table and the factory programs.
//
// A micro-montage machine. It remembers the last seconds of what it hears and keeps cutting fragments out of that
// memory at random places, playing them back one after another: each with its own start point, its own pitch (which
// may slide from one interval to another across the fragment), its own place in the stereo field, forwards or
// backwards, or left out altogether.
//
// Signal flow (stereo):
//
//   in --(+)--> memory (8 s ring per channel; Freeze stops the writing) --> up to 6 fragment players --> wet
//        ^                                                                         |
//        +------------------ Feedback (soft-limited) <-----------------------------+
//
// A new fragment starts when the one before enters its fade-out, so the fades always add up to one: Envelope sets how
// long those fades are (0 = hard splices, 100 = each fragment is one smooth swell).
//
// Controls (the order is permanent once released: append only):
//   Fragment   length of a fragment, 1 ms .. 3 s                (pad, up / down)
//   Delay      how far back in the memory a fragment may start, 0 .. 3 s; each one picks its own spot   (pad, left / right)
//   Density    chance that a fragment plays at all; the rest are silence
//   Feedback   wet back into the memory: fragments of fragments
//   Pitch In   interval at the start of a fragment, -24 .. +24 semitones
//   Pitch Out  interval at its end: different from Pitch In = every fragment slides
//   Rand Pitch random interval added per fragment, 100 % = up to an octave either way
//   Envelope   splice shape, hard .. smooth
//   Stereo     how far fragments are thrown left and right
//   Reverse    chance that a fragment plays backwards
//   Rand Size  random variation of the fragment length
//   Freeze     stop recording: the machine keeps shuffling the last three seconds it heard
//
// Our reading of the classic "shuffling" idea; no code, numbers or artwork were taken from anywhere (docs/DESIGN.md).
// CPU: six players x two cubic reads per sample at most; no transcendental functions per sample.
//
// SPDX-License-Identifier: MIT
#ifndef SHF_ENGINE_H
#define SHF_ENGINE_H

#include "lab_kit.h"

namespace shf {

using namespace lab;

enum P { kFragment, kDelay, kDensity, kFeedback, kPitchIn, kPitchOut, kRandPitch, kEnvelope, kStereo, kReverse, kRandSize,
         kFreeze, kNum };

class Engine
{
public:
    static constexpr int kNum = shf::kNum;
    static constexpr int kPadX = kDelay, kPadY = kFragment;
    static constexpr Desc kDesc[kNum] = {
        { "fragment", "Fragment",   1.0f, 3000.0f, 120.0f, kLog,    uMs,   true,  nullptr },
        { "delay",    "Delay",      0.0f, 3000.0f, 400.0f, kSkew,   uMs,   true,  nullptr },
        { "density",  "Density",    0.0f, 100.0f,  100.0f, kLin,    uPct,  true,  nullptr },
        { "feedback", "Feedback",   0.0f, 100.0f,  0.0f,   kLin,    uPct,  true,  nullptr },
        { "pitchin",  "Pitch In",  -24.0f, 24.0f,  0.0f,   kLin,    uSemi, true,  nullptr },
        { "pitchout", "Pitch Out", -24.0f, 24.0f,  0.0f,   kLin,    uSemi, true,  nullptr },
        { "randpitch", "Rand Pitch", 0.0f, 100.0f, 0.0f,   kLin,    uPct,  true,  nullptr },
        { "envelope", "Envelope",   0.0f, 100.0f,  50.0f,  kLin,    uPct,  true,  nullptr },
        { "stereo",   "Stereo",     0.0f, 100.0f,  60.0f,  kLin,    uPct,  true,  nullptr },
        { "reverse",  "Reverse",    0.0f, 100.0f,  0.0f,   kLin,    uPct,  true,  nullptr },
        { "randsize", "Rand Size",  0.0f, 100.0f,  0.0f,   kLin,    uPct,  true,  nullptr },
        { "freeze",   "Freeze",     0.0f, 1.0f,    0.0f,   kSwitch, uNone, false, nullptr },
    };
    static bool format(int, float, char*, size_t) { return false; }

    struct Prog { const char* name; float v[kNum]; float mix, glide, wander; };
    //                      frag  delay dens  fb    pIn  pOut  rPit env  ster  rev  rSize frz     mix  glide wander
    static constexpr Prog kProgs[] = {
        { "Shuffle",          { 120, 400,  100, 0,    0,   0,   0,   50,  60,  0,   0,   0 },   100, 2.0f, 0 },
        { "Micro Montage",    { 35,  900,  100, 0,    0,   0,   0,   30,  100, 0,   30,  0 },   100, 1.5f, 0 },
        { "Tape Splices",     { 260, 1500, 85,  20,   0,   0,   0,   8,   40,  0,   20,  0 },   100, 2.0f, 0 },
        { "Falling Shards",   { 90,  700,  90,  35,   12,  -12, 10,  60,  100, 0,   40,  0 },   100, 3.0f, 10 },
        { "Rising Dust",      { 60,  500,  70,  45,   -12, 7,   15,  80,  100, 0,   50,  0 },   85,  3.0f, 0 },
        { "Backwards Rain",   { 180, 1200, 100, 25,   0,   0,   0,   70,  80,  100, 30,  0 },   100, 2.5f, 0 },
        { "Stutter Gate",     { 24,  30,   55,  0,    0,   0,   0,   5,   20,  0,   0,   0 },   100, 0.5f, 0 },
        { "Octave Cloud",     { 140, 2000, 100, 50,   12,  12,  0,   100, 100, 20,  60,  0 },   70,  4.0f, 20 },
        { "Granite Drone",    { 900, 2800, 100, 82,   -12, -12, 4,   70,  100, 30,  50,  0 },   100, 6.0f, 15 },
        { "Bird Machine",     { 18,  300,  60,  55,   19,  24,  60,  40,  100, 0,   70,  0 },   80,  2.0f, 30 },
        { "Half Remembered",  { 400, 3000, 92,  40,   0,   -5,  3,   90,  70,  40,  40,  0 },   70,  5.0f, 25 },
        { "Wanderer",         { 80,  600,  100, 20,   0,   0,   0,   50,  80,  10,  20,  0 },   100, 2.0f, 70 },
    };
    static constexpr int kNumProgs = (int)(sizeof(kProgs) / sizeof(kProgs[0]));

    void prepare(float fs)
    {
        fs_ = fs;
        mem_[0].alloc((int)(fs * kMemSeconds) + 64);
        mem_[1].alloc((int)(fs * kMemSeconds) + 64);
        reset();
    }

    void reset()
    {
        mem_[0].clear(); mem_[1].clear();
        for (Voice& v : voice_) v.on = false;
        rng_.seed(0x5aff1e5u);
        next_ = 0;
    }

    // n <= lab::kChunk; in and out never overlap. Writes the wet signal only.
    void process(const float* v, const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        set_.fragment = clampf(v[kFragment], 1.0f, 3000.0f) * 0.001f * fs_;
        set_.delay = clampf(v[kDelay], 0.0f, 3000.0f) * 0.001f * fs_;
        set_.density = clampf(v[kDensity], 0.0f, 100.0f) * 0.01f;
        set_.pitchIn = clampf(v[kPitchIn], -24.0f, 24.0f);
        set_.pitchOut = clampf(v[kPitchOut], -24.0f, 24.0f);
        set_.randPitch = clampf(v[kRandPitch], 0.0f, 100.0f) * 0.12f;         // 100 % = 12 semitones
        set_.edge = 0.01f + 0.49f * clampf(v[kEnvelope], 0.0f, 100.0f) * 0.01f;
        set_.stereo = clampf(v[kStereo], 0.0f, 100.0f) * 0.01f;
        set_.reverse = clampf(v[kReverse], 0.0f, 100.0f) * 0.01f;
        set_.randSize = clampf(v[kRandSize], 0.0f, 100.0f) * 0.01f;
        const float fb = clampf(v[kFeedback], 0.0f, 100.0f) * 0.009f;          // 100 % = 0.9
        const bool frozen = v[kFreeze] >= 0.5f;
        const float adv = frozen ? 0.0f : 1.0f;
        const float span = std::min(3.0f * fs_, (float)(mem_[0].size() - 16));
        const float top = (float)(mem_[0].size() - 8);

        for (int i = 0; i < n; ++i)
        {
            if (--next_ <= 0) spawn();
            float l = 0.0f, r = 0.0f;
            for (Voice& vc : voice_)
            {
                if (!vc.on) continue;
                if (!vc.silent)
                {
                    const float e = grainEnv(vc.ph, vc.edge);
                    l += mem_[0].tapCubic(vc.d) * e * vc.gl;
                    r += mem_[1].tapCubic(vc.d) * e * vc.gr;
                }
                vc.d += adv - (vc.r0 + (vc.r1 - vc.r0) * vc.ph);               // the write head runs away at 1, we follow at r
                if (frozen) { if (vc.d < 3.0f) vc.d += span; else if (vc.d > span) vc.d -= span; }
                else vc.d = clampf(vc.d, 3.0f, top);
                vc.ph += vc.dph;
                if (vc.ph >= 1.0f) vc.on = false;
            }
            outL[i] = l;
            outR[i] = r;
            if (!frozen)
            {
                mem_[0].write(inL[i] + fb * softLimit(l));
                mem_[1].write(inR[i] + fb * softLimit(r));
            }
        }
    }

private:
    static constexpr float kMemSeconds = 8.0f;
    static constexpr int kVoices = 6;
    struct Voice { bool on = false, silent = false; float d = 0, r0 = 1, r1 = 1, ph = 0, dph = 0, gl = 1, gr = 1, edge = 0.5f; };
    struct Settings { float fragment, delay, density, pitchIn, pitchOut, randPitch, edge, stereo, reverse, randSize; };

    void spawn()
    {
        const float len = std::max(16.0f, set_.fragment * (1.0f + 0.9f * set_.randSize * rng_.b()));
        next_ = std::max(8, (int)(len * (1.0f - set_.edge)));
        Voice* vc = nullptr;
        for (Voice& c : voice_) if (!c.on) { vc = &c; break; }
        if (vc == nullptr) return;                                             // all busy: this splice is skipped
        vc->on = true;
        vc->silent = rng_.f() >= set_.density;
        vc->ph = 0.0f;
        vc->dph = 1.0f / len;
        vc->edge = set_.edge;
        const float rp = set_.randPitch * rng_.b();
        float r0 = semiToRatio(set_.pitchIn + rp), r1 = semiToRatio(set_.pitchOut + rp);
        if (rng_.f() < set_.reverse) { r0 = -r0; r1 = -r1; }
        vc->r0 = r0; vc->r1 = r1;
        const float pan = set_.stereo * rng_.b();
        vc->gl = pan > 0.0f ? 1.0f - pan : 1.0f;
        vc->gr = pan < 0.0f ? 1.0f + pan : 1.0f;
        // where in the memory: a random spot within Delay, moved back far enough that a fast fragment cannot overtake
        // the write head, and forward enough that a slow or reversed one does not run off the far end
        const float travel = (1.0f - 0.5f * (r0 + r1)) * len;                  // how much d changes over the fragment
        const float top = (float)(mem_[0].size() - 8);
        float d = 4.0f + set_.delay * rng_.f();
        if (travel < 0.0f) d = std::max(d, 4.0f - travel);
        if (d + std::max(travel, 0.0f) > top) d = std::max(4.0f, top - std::max(travel, 0.0f));
        vc->d = d;
    }

    float fs_ = 44100.0f;
    Ring mem_[2];
    Voice voice_[kVoices];
    Settings set_{};
    Rng rng_;
    int next_ = 0;
};

}  // namespace shf

#endif  // SHF_ENGINE_H
