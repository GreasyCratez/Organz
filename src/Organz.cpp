// Organz.cpp - Organz: classic 60s tonewheel, pipe and combo organ effect for standalone MPCs.
//
// SPDX-License-Identifier: MIT
//
// Nine polyphonic organ voices (Fat & Full, Jazz, Gospel, Classic Rock, Bottom End, Octaves, Cathedral,
// Combo 60s and Bell Organ) driven by a low-latency 9-drawbar algebraic harmonic bank with per-band onset
// key-click/percussion, preset-voiced Mod (Chorus / Tremolo / Vibrato) and Click controls, stereo Rotary
// speaker, warm ADAA tube Drive, Tone, Attack, Sustain, Spread and a BENT circuit-bending page.

#include "mpc_plugin.h"
#include "gc_preset_report.h"
#include "organz_engine.h"
#include "organz_params.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace orgp;

class Organz : public mpc::Plugin
{
public:
    Organz() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        auto knob = [&](const char* id, const char* name, float def) { addParam(floatParam(id, name, 0.0f, 100.0f, def, "", 0)); };
        addParam(floatParam("level", "Level", -24.0f, 12.0f, 0.0f, "", 1));
        knob("dry", "Dry", 50);
        knob("organ", "Organ", 75);
        knob("mod", "Mod", 42);
        knob("click", "Click", 45);
        addParam(choiceParam("voice", "Voice", { "Fat & Full", "Jazz", "Gospel", "Classic Rock", "Bottom End",
                                                 "Octaves", "Cathedral", "Combo 60s", "Bell Organ" }, 0));
        addParam(boolParam("engage", "Engage", true));
        knob("tone", "Tone", 50);
        knob("drive", "Drive", 22);
        knob("rotary", "Rotary", 35);
        knob("attack", "Attack", 8);
        knob("sustain", "Sustain", 30);
        knob("spread", "Spread", 60);
        // BENT (GC-146)
        knob("b_slip", "Slip", 0);
        knob("b_bleed", "Bleed", 0);
        knob("b_arc", "Arc", 0);
        knob("b_clock", "Clock", 0);
        knob("b_hum", "Hum", 0);
        knob("b_cross", "Cross", 0);
        addParam(choiceParam("b_wheels", "Wheels", { "Stock", "Worn", "Hot" }, 0));
        addParam(boolParam("b_bend", "Bend", false));

        if (numParams() != kNumParams) mpc::log("Organz: parameter count mismatch");
        engine_.reset(new org::Engine());
        addPrograms();
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 44100.0, std::memory_order_release);
        resetPending_.store(true, std::memory_order_release);
    }

    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        const double newFs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        if (newFs > 0.0) { engine_->prepare(newFs); resetPending_.store(false, std::memory_order_release); }
        else if (resetPending_.exchange(false, std::memory_order_acq_rel)) engine_->reset();

        org::Settings s;
        for (int i = 0; i < kNumParams; ++i) s.v[i] = get(i);
        engine_->set(s);

        const int n = ctx.numFrames;
        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        engine_->process(inL, inR, outL, outR, n);
    }

    bool formatValue(int index, float v, std::string& out) override
    {
        char buf[40];
        const int iv = (int)std::lround(v);
        auto pct = [&](float x) { std::snprintf(buf, sizeof buf, "%d %%", (int)std::lround(x)); return std::string(buf); };
        switch (index)
        {
            case kLevel: std::snprintf(buf, sizeof buf, "%+.1f dB", (double)v); out = buf; return true;
            case kDry: case kOrgan: case kMod: case kClick: case kDrive: case kRotary: case kSustain: case kSpread:
                out = iv <= 0 ? "Off" : pct(v); return true;
            case kAttack:
            {
                const double ms = (0.003 + 0.45 * (v * 0.01) * (v * 0.01)) * 1000.0;
                std::snprintf(buf, sizeof buf, "%.0f ms", ms); out = buf; return true;
            }
            case kTone:
                if (std::fabs(v - 50.0f) < 1.5f) { out = "Flat"; return true; }
                std::snprintf(buf, sizeof buf, "%s %d", v < 50.0f ? "Dark" : "Bright", (int)std::lround(std::fabs(v - 50.0f) * 2.0f));
                out = buf; return true;
            case kBSlip: case kBBleed: case kBArc: case kBClock: case kBHum: case kBCross:
                out = iv <= 0 ? "Off" : pct(v); return true;
            default: break;
        }
        return false;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Organz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('O', 'r', 'g', 'z');
        i.version = 1000;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.wantsMidi = false;
        i.tailSamples = 0;
        return i;
    }

    void addPrograms()
    {
        std::vector<float> def((size_t)numParams());
        for (int i = 0; i < numParams(); ++i) def[(size_t)i] = param(i).def;
        struct KV { int p; float v; };
        auto prog = [&](const char* name, std::initializer_list<KV> kv) {
            std::vector<float> v = def;
            for (const KV& x : kv) v[(size_t)x.p] = x.v;
            addProgram(name, v);
        };
        prog("Init", {});
        prog("Full Sanctuary", { { kVoice, 0 }, { kDry, 30 }, { kOrgan, 85 }, { kMod, 48 }, { kClick, 50 }, { kRotary, 45 } });
        prog("Late Night Jazz", { { kVoice, 1 }, { kDry, 20 }, { kOrgan, 88 }, { kMod, 36 }, { kClick, 72 }, { kDrive, 18 }, { kRotary, 55 } });
        prog("Sunday Gospel", { { kVoice, 2 }, { kDry, 25 }, { kOrgan, 86 }, { kMod, 62 }, { kClick, 65 }, { kRotary, 70 }, { kSpread, 80 } });
        prog("60s Rock Spin", { { kVoice, 3 }, { kDry, 30 }, { kOrgan, 85 }, { kMod, 70 }, { kClick, 55 }, { kDrive, 58 }, { kRotary, 65 } });
        prog("Sub Pedal Bass", { { kVoice, 4 }, { kDry, 25 }, { kOrgan, 88 }, { kMod, 20 }, { kClick, 25 }, { kTone, 38 }, { kRotary, 15 } });
        prog("High Octaves", { { kVoice, 5 }, { kDry, 35 }, { kOrgan, 82 }, { kMod, 45 }, { kClick, 58 }, { kDrive, 35 } });
        prog("Stone Cathedral", { { kVoice, 6 }, { kDry, 20 }, { kOrgan, 90 }, { kMod, 32 }, { kClick, 42 }, { kSustain, 65 }, { kSpread, 85 } });
        prog("Garage Combo 66", { { kVoice, 7 }, { kDry, 25 }, { kOrgan, 85 }, { kMod, 58 }, { kClick, 55 }, { kDrive, 32 }, { kRotary, 10 } });
        prog("Electric Bell Chime", { { kVoice, 8 }, { kDry, 35 }, { kOrgan, 82 }, { kMod, 44 }, { kClick, 78 }, { kSustain, 42 }, { kRotary, 20 } });
        prog("Slow Swell Pad", { { kVoice, 6 }, { kDry, 30 }, { kOrgan, 82 }, { kMod, 25 }, { kClick, 30 }, { kAttack, 62 }, { kSustain, 72 } });
        prog("Dusty Soul Loop", { { kVoice, 1 }, { kDry, 45 }, { kOrgan, 72 }, { kMod, 40 }, { kClick, 48 }, { kTone, 36 }, { kDrive, 38 } });
        prog("Bent: Slipping Belt", { { kVoice, 0 }, { kDry, 20 }, { kOrgan, 88 }, { kBend, 1 }, { kBSlip, 65 }, { kBBleed, 50 }, { kBWheels, 1 } });
        prog("Bent: Dirty Busbar", { { kVoice, 3 }, { kDry, 25 }, { kOrgan, 85 }, { kBend, 1 }, { kBArc, 75 }, { kBHum, 28 }, { kBWheels, 2 } });
        prog("Bent: Crossed Stops", { { kVoice, 7 }, { kDry, 25 }, { kOrgan, 85 }, { kBend, 1 }, { kBCross, 72 }, { kBClock, 55 } });
        prog("Bent: Worn Generator", { { kVoice, 2 }, { kDry, 20 }, { kOrgan, 88 }, { kBend, 1 }, { kBBleed, 70 }, { kBHum, 22 }, { kBWheels, 1 } });
        prog("Porch Hymn", { { kVoice, 2 }, { kDry, 45 }, { kOrgan, 72 }, { kMod, 30 }, { kClick, 35 }, { kRotary, 30 }, { kTone, 44 } });
        prog("Smoke Ring Trio", { { kVoice, 1 }, { kDry, 25 }, { kOrgan, 85 }, { kMod, 50 }, { kClick, 80 }, { kDrive, 42 }, { kRotary, 80 } });
        prog("Vaulted Hum", { { kVoice, 6 }, { kDry, 15 }, { kOrgan, 92 }, { kMod, 18 }, { kClick, 20 }, { kAttack, 40 }, { kSustain, 85 }, { kSpread, 95 } });
        prog("Seaside Arcade", { { kVoice, 7 }, { kDry, 30 }, { kOrgan, 80 }, { kMod, 78 }, { kClick, 62 }, { kTone, 62 }, { kRotary, 0 } });
        prog("Growling Cabinet", { { kVoice, 3 }, { kDry, 10 }, { kOrgan, 85 }, { kMod, 82 }, { kClick, 68 }, { kDrive, 80 }, { kRotary, 90 } });
    }

    std::unique_ptr<org::Engine> engine_;
    std::atomic<double> pendingFs_{ 0.0 };
    std::atomic<bool> resetPending_{ true };
};

GC_PLUGIN_ENTRY(Organz)
