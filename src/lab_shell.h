// lab_shell.h - the plugin shell shared by the GreasyCratez "Lab" set (see lab_kit.h).
//
// THE SAME FILE IN EVERY PLUGIN OF THE SET. The master copy is plugins/Shufflez/src/lab_shell.h.
//
// A tool is an Engine (its sound, its parameter table, its programs) and an Id (name, uid, version). The shell adds
// what every tool of the set has, in the same place:
//
//   parameter 0            Level     output level of the whole plugin (the host nudges parameter 0 on every load)
//   parameters 1 .. N      the tool's own controls, in the Engine's order
//   N + 1                  Mix       dry / wet; at 0 % the output is the input, sample for sample
//   N + 2                  Glide     0 .. 30 s: a preset pick morphs every continuous control from where it is to the
//                                    preset's value in this time (the picked preset's own Glide). One knob turned by
//                                    hand is never slowed down: only a change of three or more controls at once glides.
//   N + 3                  Wander    0 .. 100 %: slow random drift of the two controls on the XY pad
//
// Signal flow:  in -> copy (the MPC processes in place) -> Engine (wet only, blocks of at most lab::kChunk frames)
//               -> guard (a non-finite or runaway block resets the engine) -> soft ceiling just under full scale -> Mix with the copy -> Level -> out
//
// Realtime: nothing is allocated, locked, logged or sent to the host in process(). prepare() (which sizes the engine's
// memories) runs on the host's thread and keeps clear of a running process() with two flags; reset() only raises a flag.
// MIDI: the MPC gives effects none.
//
// SPDX-License-Identifier: MIT
#ifndef LAB_SHELL_H
#define LAB_SHELL_H

#include "mpc_plugin.h"
#include "lab_kit.h"

#include <atomic>
#include <chrono>
#include <thread>
#include <cstdio>
#include <string>
#include <vector>

namespace lab {

// The text for a value, by unit. Returns false to let the SDK print the plain number.
inline bool formatUnit(Unit u, float v, std::string& out)
{
    char b[48];
    switch (u)
    {
        case uPct:   std::snprintf(b, sizeof b, "%d %%", (int)std::lround(v)); break;
        case uMs:
            if (v < 9.95f) std::snprintf(b, sizeof b, "%.1f ms", (double)v);
            else if (v < 999.5f) std::snprintf(b, sizeof b, "%d ms", (int)std::lround(v));
            else std::snprintf(b, sizeof b, "%.2f s", (double)v * 0.001);
            break;
        case uSec:
            if (v < 0.0005f) std::snprintf(b, sizeof b, "Off");
            else if (v < 0.9995f) std::snprintf(b, sizeof b, "%d ms", (int)std::lround(v * 1000.0f));
            else std::snprintf(b, sizeof b, "%.1f s", (double)v);
            break;
        case uHz:
            if (std::fabs(v) < 9.95f) std::snprintf(b, sizeof b, "%.2f Hz", (double)v);
            else if (std::fabs(v) < 999.5f) std::snprintf(b, sizeof b, "%d Hz", (int)std::lround(v));
            else std::snprintf(b, sizeof b, "%.2f kHz", (double)v * 0.001);
            break;
        case uDb:
            if (std::fabs(v) < 0.05f) std::snprintf(b, sizeof b, "0 dB");
            else std::snprintf(b, sizeof b, "%+.1f dB", (double)v);
            break;
        case uSemi:
            if (std::fabs(v) < 0.005f) std::snprintf(b, sizeof b, "0 st");
            else std::snprintf(b, sizeof b, "%+.2f st", (double)v);
            break;
        case uCents: std::snprintf(b, sizeof b, "%+d ct", (int)std::lround(v)); break;
        case uTimes: std::snprintf(b, sizeof b, "x %.2f", (double)v); break;
        case uInt:   std::snprintf(b, sizeof b, "%d", (int)std::lround(v)); break;
        case uDeg:   std::snprintf(b, sizeof b, "%+d deg", (int)std::lround(v)); break;
        default: return false;
    }
    out = b;
    return true;
}

template <class Engine, class Id>
class Shell : public mpc::Plugin
{
public:
    static constexpr int kN = Engine::kNum;                 // the tool's own controls
    static constexpr int kLevel = 0, kTool0 = 1, kMix = kN + 1, kGlide = kN + 2, kWander = kN + 3, kNumParams = kN + 4;

    Shell() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        addParam(floatParam("level", "Level", -24.0f, 12.0f, 0.0f, "", 1));
        for (int i = 0; i < kN; ++i)
        {
            const Desc& d = Engine::kDesc[i];
            switch (d.kind)
            {
                case kLog:    addParam(logParam(d.id, d.name, d.lo, d.hi, d.def, "", 2)); break;
                case kSkew:   addParam(floatParam(d.id, d.name, d.lo, d.hi, d.def, "", 2, kSkewPower)); break;
                case kSwitch: addParam(boolParam(d.id, d.name, d.def >= 0.5f)); break;
                case kChoice: addParam(choiceParam(d.id, d.name, std::vector<std::string>(d.choices, d.choices + (int)d.hi + 1),
                                                   (int)d.def)); break;
                default:      addParam(floatParam(d.id, d.name, d.lo, d.hi, d.def, "", 2)); break;
            }
        }
        addParam(floatParam("mix", "Mix", 0.0f, 100.0f, Engine::kProgs[0].mix, "", 0));
        addParam(floatParam("glide", "Glide", 0.0f, 30.0f, Engine::kProgs[0].glide, "", 2, kSkewPower));
        addParam(floatParam("wander", "Wander", 0.0f, 100.0f, Engine::kProgs[0].wander, "", 0));
        if (numParams() != kNumParams) mpc::log("lab shell: parameter count mismatch");
        for (int k = 0; k < Engine::kNumProgs; ++k)
        {
            const auto& p = Engine::kProgs[k];
            std::vector<float> v((size_t)kNumParams, 0.0f);
            for (int i = 0; i < kN; ++i) v[(size_t)(kTool0 + i)] = p.v[i];
            v[(size_t)kMix] = p.mix; v[(size_t)kGlide] = p.glide; v[(size_t)kWander] = p.wander;
            addProgram(p.name, v);
        }
        for (int i = 0; i < kN; ++i) cur_[i] = tgt_[i] = Engine::kDesc[i].def;
    }

    // The engine sizes its memories here, on the host's thread, never in process(). A host may call this while audio
    // runs, so the two keep out of each other's way without a lock: prepare() raises a flag and waits for the block in
    // flight to finish; process() passes the input through untouched while the flag is up.
    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        preparing_.store(true);
        for (int i = 0; i < 2000 && inAudio_.load(); ++i) std::this_thread::sleep_for(std::chrono::microseconds(100));
        fs_ = (float)(sampleRate > 1000.0 ? sampleRate : 44100.0);
        engine_.prepare(fs_);
        resetPending_.store(true);
        preparing_.store(false);
    }
    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        mpc::ScopedDenormalsOff noDenormals;
        struct InAudio { std::atomic<bool>& f; explicit InAudio(std::atomic<bool>& x) : f(x) { f.store(true); } ~InAudio() { f.store(false); } } inAudio(inAudio_);
        if (preparing_.load())
        {
            for (int c = 0; c < ctx.numOutputs && ctx.numInputs > 0; ++c)
            {
                const float* in = ctx.inputs[c < ctx.numInputs ? c : 0];
                if (ctx.outputs[c] != in) std::memmove(ctx.outputs[c], in, sizeof(float) * (size_t)ctx.numFrames);
            }
            return;
        }
        if (resetPending_.exchange(false, std::memory_order_acq_rel)) { engine_.reset(); resetShell(); }
        if (ctx.numInputs < 1 || ctx.numOutputs < 1 || ctx.numFrames < 1) return;
        readTargets();

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : inL;
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        const float mixT = clampf(get(kMix) * 0.01f, 0.0f, 1.0f);
        const float gainT = levelGain();
        const float slew = 1.0f / (0.02f * fs_);                    // a full turn of Mix takes 20 ms: no zipper, exact ends
        float dryL[kChunk], dryR[kChunk], wetL[kChunk], wetR[kChunk], v[kN];

        for (int pos = 0; pos < ctx.numFrames; pos += kChunk)
        {
            const int n = std::min(kChunk, ctx.numFrames - pos);
            std::memcpy(dryL, inL + pos, sizeof(float) * (size_t)n);
            std::memcpy(dryR, inR + pos, sizeof(float) * (size_t)n);
            advance(n, v);
            engine_.process(v, dryL, dryR, wetL, wetR, n);
            bool bad = false;
            for (int i = 0; i < n; ++i) bad = bad || !(std::fabs(wetL[i]) < 64.0f) || !(std::fabs(wetR[i]) < 64.0f);
            if (bad)
            {
                engine_.reset();
                std::memset(wetL, 0, sizeof wetL);
                std::memset(wetR, 0, sizeof wetR);
            }
            for (int i = 0; i < n; ++i)
            {
                mix_ += clampf(mixT - mix_, -slew, slew);
                gain_ += clampf(gainT - gain_, -slew, slew);
                const float d = 1.0f - mix_;
                outL[pos + i] = (dryL[i] * d + softUnity(wetL[i]) * mix_) * gain_;
                if (outR != nullptr) outR[pos + i] = (dryR[i] * d + softUnity(wetR[i]) * mix_) * gain_;
            }
        }
    }

    bool formatValue(int index, float v, std::string& out) override
    {
        if (index == kLevel) return formatUnit(uDb, v, out);
        if (index == kMix || index == kWander) return formatUnit(uPct, v, out);
        if (index == kGlide) return formatUnit(uSec, v, out);
        if (index < kTool0 || index >= kTool0 + kN) return false;
        const Desc& d = Engine::kDesc[index - kTool0];
        if (d.kind == kSwitch || d.kind == kChoice) return false;
        char b[48];
        if (Engine::format(index - kTool0, v, b, sizeof b)) { out = b; return true; }
        return formatUnit(d.unit, v, out);
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = Id::kName;
        i.vendor = "GreasyCratez";
        i.uniqueId = Id::kUid;              // == "uid" in plugin.json
        i.version = Id::kVersion;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.wantsMidi = false;
        i.tailSamples = 0;
        return i;
    }

    // The host stores 0 dB as 0.666667 of the knob's travel, which is not quite 0 dB: anything within a hundredth of a
    // dB is unity, so that Mix 0 % really is the input.
    float levelGain() const
    {
        const float db = clampf(get(kLevel), -24.0f, 12.0f);
        return std::fabs(db) < 0.01f ? 1.0f : dbToGain(db);
    }

    void resetShell()
    {
        snap_ = true;
        mix_ = clampf(get(kMix) * 0.01f, 0.0f, 1.0f);
        gain_ = levelGain();
        for (int a = 0; a < 2; ++a) { wanTgt_[a] = 0.0f; wan_[a].y = 0.0f; wanLeft_[a] = 0; }
        rng_.seed(0x51ab1e5u);
    }

    // Once a block: which controls moved? Three or more at once is a preset pick (or a state load), and those glide.
    void readTargets()
    {
        int moved = 0;
        bool changed[kN];
        for (int i = 0; i < kN; ++i)
        {
            const float t = get(kTool0 + i);
            changed[i] = t != tgt_[i];
            tgt_[i] = t;
            if (changed[i] && Engine::kDesc[i].glide) ++moved;
        }
        const float glide = clampf(get(kGlide), 0.0f, 30.0f);
        const bool morph = !snap_ && moved >= 3 && glide > 0.0005f;
        for (int i = 0; i < kN; ++i)
        {
            if (snap_ || !Engine::kDesc[i].glide) { cur_[i] = tgt_[i]; left_[i] = 0; continue; }
            if (!changed[i]) continue;
            if (morph)
            {
                from_[i] = toNorm(Engine::kDesc[i], cur_[i]);
                to_[i] = toNorm(Engine::kDesc[i], tgt_[i]);
                span_[i] = left_[i] = std::max(1, (int)(glide * fs_));
            }
            else { cur_[i] = tgt_[i]; left_[i] = 0; }     // a knob turned by hand: at once, and it leaves a running morph
        }
        snap_ = false;
    }

    // One engine block further: the morph moves on, Wander drifts the pad's two controls.
    void advance(int n, float* v)
    {
        for (int i = 0; i < kN; ++i)
        {
            if (left_[i] > 0)
            {
                left_[i] = std::max(0, left_[i] - n);
                const float t = 1.0f - (float)left_[i] / (float)span_[i];
                cur_[i] = left_[i] == 0 ? tgt_[i] : toPlain(Engine::kDesc[i], from_[i] + (to_[i] - from_[i]) * t);
            }
            v[i] = cur_[i];
        }
        const float amount = clampf(get(kWander) * 0.01f, 0.0f, 1.0f);
        const float a = OnePole::coef(0.45f, fs_ / (float)n);
        for (int axis = 0; axis < 2; ++axis)
        {
            wanLeft_[axis] -= n;
            if (wanLeft_[axis] <= 0)
            {
                wanTgt_[axis] = rng_.b();
                wanLeft_[axis] = (int)(fs_ * (0.35f + 1.4f * rng_.f()));
            }
            const float w = wan_[axis].run(wanTgt_[axis], a);
            const int p = axis == 0 ? Engine::kPadX : Engine::kPadY;
            if (p < 0 || amount <= 0.0f) continue;
            const Desc& d = Engine::kDesc[p];
            v[p] = toPlain(d, clampf(toNorm(d, v[p]) + 0.4f * amount * w, 0.0f, 1.0f));
        }
    }

    Engine engine_;
    std::atomic<bool> resetPending_{ false }, preparing_{ false }, inAudio_{ false };
    float fs_ = 44100.0f, mix_ = 1.0f, gain_ = 1.0f;
    bool snap_ = true;
    float cur_[kN], tgt_[kN], from_[kN] = {}, to_[kN] = {};
    int left_[kN] = {}, span_[kN] = {};
    Rng rng_;
    OnePole wan_[2];
    float wanTgt_[2] = {};
    int wanLeft_[2] = {};
};

}  // namespace lab

#endif  // LAB_SHELL_H
