// organz_engine.h - Organz: 9-voice classic 60s tonewheel, pipe & combo organ engine (modeled on B9).
//
// SPDX-License-Identifier: MIT
//
// Signal flow:
//   in L/R --+--------------------------------------------------> DRY VOL ---------------------------------+
//            +-> mono -> DrawbarBank (9 polyphonic algebraic drawbars + per-band onset click/percussion)   |
//                     -> Voice Shaper (Combo reed formant, Cathedral pipe EQ, Rock tube grit, Bell chime)  |
//                     -> Voice Mod (Chorus 1-6 / Tremolo 7 & 9 / Vibrato 8; Mod 0 = Off)                   |
//                     -> Stereo Rotary Cab (800 Hz crossover, opposing horn & drum, Doppler + AM)          |
//                     -> Organ Chamber / Sustain tail (Cathedral hall + Sustain hold)                      |
//                     -> Tone tilt -> ADAA Drive -> BENT (Slip, Bleed, Arc, Clock, Hum, Cross, Wheels)     |
//                     -> Wet-level governor -> ORGAN VOL -> Equal-power blend -> Level -> ceiling -> out
#pragma once

#include "organz_bank.h"
#include "organz_params.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace org {

constexpr int kChunk = 16;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float clean(float x) { return x > -8.0f && x < 8.0f ? x : (x >= 8.0f && x < 1.0e30f ? 8.0f : x <= -8.0f && x > -1.0e30f ? -8.0f : 0.0f); }
inline float fastSin(float x)
{
    x = x - 6.2831853f * std::floor(x * 0.15915494f + 0.5f);
    const float y = 1.2732395f * x - 0.4052847f * x * std::fabs(x);
    return 0.225f * (y * std::fabs(y) - y) + y;
}

struct Svf {
    float s1 = 0, s2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1;
    void set(float hz, float q, float fs)
    {
        const float g = std::tan(kPi * clampf(hz, 20.0f, 0.44f * fs) / fs);
        k = 1.0f / std::max(0.35f, q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void tick(float x, float& lp, float& bp, float& hp)
    {
        const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    inline float lp(float x) { float l, b, h; tick(x, l, b, h); return l; }
    inline float bp(float x) { float l, b, h; tick(x, l, b, h); return b; }
    inline float hp(float x) { float l, b, h; tick(x, l, b, h); return h; }
    void clear() { s1 = s2 = 0.0f; }
};

struct AdaaDrive {
    float x1 = 0.0f, f1 = 1.0f;
    void clear() { x1 = 0.0f; f1 = 1.0f; }
    inline float tick(float x)
    {
        const float f = std::sqrt(1.0f + x * x), d = x - x1;
        float y;
        if (std::fabs(d) > 1.0e-3f) y = (f - f1) / d;
        else { const float m = 0.5f * (x + x1); y = m / std::sqrt(1.0f + m * m); }
        x1 = x; f1 = f;
        return y;
    }
};

// Scanner Chorus / Combo Vibrato + Compact Two-Rotor Stereo Speaker
struct OrganModRotary {
    static constexpr int kLen = 2048;
    float dBuf[kLen] = {}, hBuf[kLen] = {};
    int w = 0;
    float modPh = 0.0f, hornPh = 0.0f, drumPh = 0.0f;
    Svf xover;

    void clear()
    {
        std::memset(dBuf, 0, sizeof dBuf); std::memset(hBuf, 0, sizeof hBuf);
        w = 0; modPh = hornPh = drumPh = 0.0f; xover.clear();
    }
    inline float read(const float* b, float d) const
    {
        const float p = (float)w - d + (float)kLen * 2.0f;
        const int i = (int)p; const float f = p - (float)i;
        return b[i & (kLen - 1)] + f * (b[(i + 1) & (kLen - 1)] - b[i & (kLen - 1)]);
    }
    void tick(float x, float side, int modType, float modRate, float modDepth, float rotAmt, float spr, float fs, float& oL, float& oR)
    {
        w = (w + 1) & (kLen - 1);
        dBuf[w] = x;
        const float ms = fs * 0.001f;
        float mL = x + side * spr * 0.35f, mR = x - side * spr * 0.35f;

        if (modRate > 0.01f && modDepth > 0.005f)
        {
            modPh += 2.0f * kPi * modRate / fs; if (modPh > 2.0f * kPi) modPh -= 2.0f * kPi;
            const float s = fastSin(modPh), c = fastSin(modPh + 1.570796f);
            if (modType == 0) // Scanner Chorus
            {
                const float dl = clampf((4.8f + 2.4f * modDepth * s) * ms, 2.0f, (float)kLen - 4.0f);
                const float dr = clampf((5.2f + 2.4f * modDepth * c) * ms, 2.0f, (float)kLen - 4.0f);
                mL = 0.60f * mL + 0.56f * read(dBuf, dl);
                mR = 0.60f * mR + 0.56f * read(dBuf, dr);
            }
            else if (modType == 1) // Tremolo (Cathedral pipe tremulant / Bell tremolo)
            {
                const float gL = 1.0f - 0.52f * modDepth * (0.5f + 0.5f * s);
                const float gR = 1.0f - 0.52f * modDepth * (0.5f + 0.5f * (s * (1.0f - spr) + c * spr));
                mL *= gL; mR *= gR;
            }
            else // Combo Vibrato (pitch modulation)
            {
                const float dl = clampf((4.2f + 2.8f * modDepth * s) * ms, 2.0f, (float)kLen - 4.0f);
                const float dr = clampf((4.2f + 2.8f * modDepth * (s * 0.85f + c * 0.15f)) * ms, 2.0f, (float)kLen - 4.0f);
                mL = read(dBuf, dl); mR = read(dBuf, dr);
            }
        }

        // Stereo Rotary Speaker (800 Hz crossover, opposing horn & drum, Doppler + AM)
        if (rotAmt > 0.01f)
        {
            const float hHz = 0.85f + 5.6f * std::min(1.0f, modRate / 6.5f);
            const float dHz = 0.72f + 4.4f * std::min(1.0f, modRate / 6.5f);
            hornPh += 2.0f * kPi * hHz / fs; if (hornPh > 2.0f * kPi) hornPh -= 2.0f * kPi;
            drumPh -= 2.0f * kPi * dHz / fs; if (drumPh < 0.0f) drumPh += 2.0f * kPi;
            float lp, bp, hp;
            xover.tick(0.5f * (mL + mR), lp, bp, hp);
            hBuf[w] = hp;
            const float hsL = fastSin(hornPh), hsR = fastSin(hornPh + 1.9f * spr);
            const float dL = clampf((2.6f + 1.15f * rotAmt * hsL) * ms, 2.0f, (float)kLen - 4.0f);
            const float dR = clampf((2.6f + 1.15f * rotAmt * hsR) * ms, 2.0f, (float)kLen - 4.0f);
            const float amHL = 0.72f + 0.32f * rotAmt * fastSin(hornPh + 1.1f);
            const float amHR = 0.72f + 0.32f * rotAmt * fastSin(hornPh + 1.1f + 1.9f * spr);
            const float amDL = 0.82f + 0.20f * rotAmt * fastSin(drumPh);
            const float amDR = 0.82f + 0.20f * rotAmt * fastSin(drumPh + 1.4f * spr);
            const float rL = lp * amDL + read(hBuf, dL) * amHL;
            const float rR = lp * amDR + read(hBuf, dR) * amHR;
            mL = mL * (1.0f - rotAmt) + rL * rotAmt;
            mR = mR * (1.0f - rotAmt) + rR * rotAmt;
        }
        oL = mL; oR = mR;
    }
};

// Compact 4-line chamber / cathedral reverb + sustain hold
struct OrganChamber {
    static constexpr int kMax = 4096;
    float d[4][kMax] = {};
    int len[4] = { 997, 1361, 1777, 2281 };
    int p[4] = {};
    float lp[4] = {}, dcX[4] = {}, dcY[4] = {};
    void prepare(float fs)
    {
        const float sc = fs / 44100.0f;
        static const int kBase[4] = { 997, 1361, 1777, 2281 };
        for (int i = 0; i < 4; ++i) len[i] = std::min(kMax - 16, std::max(64, (int)(kBase[i] * sc)));
        clear();
    }
    void clear()
    {
        std::memset(d, 0, sizeof d);
        for (int i = 0; i < 4; ++i) { p[i] = 0; lp[i] = dcX[i] = dcY[i] = 0.0f; }
    }
    void tick(float xL, float xR, float fb, float damp, float& oL, float& oR)
    {
        float y[4];
        for (int i = 0; i < 4; ++i)
        {
            const int rp = (p[i] - len[i] + kMax) & (kMax - 1);
            const float v = d[i][rp];
            const float dc = v - dcX[i] + 0.996f * dcY[i]; dcX[i] = v; dcY[i] = dc;
            lp[i] += damp * (dc - lp[i]);
            y[i] = lp[i];
        }
        const float s0 = 0.5f * (y[0] + y[1] + y[2] + y[3]);
        const float s1 = 0.5f * (y[0] - y[1] + y[2] - y[3]);
        const float s2 = 0.5f * (y[0] + y[1] - y[2] - y[3]);
        const float s3 = 0.5f * (y[0] - y[1] - y[2] + y[3]);
        const float in[4] = { xL, xR, xL, xR }, m[4] = { s0, s1, s2, s3 };
        for (int i = 0; i < 4; ++i) { d[i][p[i]] = clampf(in[i] * 0.55f + m[i] * fb, -2.5f, 2.5f); p[i] = (p[i] + 1) & (kMax - 1); }
        oL = 0.55f * (y[0] + y[2]); oR = 0.55f * (y[1] + y[3]);
    }
};

struct Settings { float v[orgp::kNumParams] = {}; };

class Engine {
public:
    Engine()
    {
        common_[0].build(44100.0);
        common_[1].build(48000.0);
        t_ = &common_[0];
        prepare(44100.0);
    }

    void prepare(double fs)
    {
        fs_ = (float)(fs > 8000.0 ? fs : 48000.0);
        if (std::fabs(fs - 44100.0) < 1.0) t_ = &common_[0];
        else if (std::fabs(fs - 48000.0) < 1.0) t_ = &common_[1];
        else { if (other_.fs != fs) other_.build(fs); t_ = &other_; }
        chamber_.prepare(fs_);
        modRot_.xover.set(800.0f, 0.707f, fs_);
        clickBp_.set(2400.0f, 1.8f, fs_);
        comboBp_.set(1350.0f, 2.2f, fs_);
        lowShelf_.set(180.0f, 0.707f, fs_);
        reset();
    }

    void reset()
    {
        bank_.clear();
        modRot_.clear();
        modRot_.xover.set(800.0f, 0.707f, fs_);
        chamber_.clear();
        driveL_.clear(); driveR_.clear();
        clickBp_.clear(); comboBp_.clear(); lowShelf_.clear();
        std::memset(crossL_, 0, sizeof crossL_); std::memset(crossR_, 0, sizeof crossR_);
        crossPos_ = 0;
        toneLpL_ = toneLpR_ = 0.0f;
        inPow_ = wetPow_ = 0.0f; gov_ = 1.0f;
        engMix_ = set_.v[orgp::kEngage] >= 0.5f ? 1.0f : 0.0f;
        first_ = true;
        humPh_ = holdClock_ = holdL_ = holdR_ = 0.0f;
        dcXL_ = dcYL_ = dcXR_ = dcYR_ = 0.0f;
        rng_ = 0xb9049a1u;
    }

    void set(const Settings& s) { set_ = s; }

    void process(const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const bool eng = set_.v[orgp::kEngage] >= 0.5f;
        if (first_) { engMix_ = eng ? 1.0f : 0.0f; first_ = false; }
        if (!eng && engMix_ <= 0.0f)
        {
            if (outL != inL) std::memmove(outL, inL, (size_t)n * sizeof(float));
            if (outR != inR) std::memmove(outR, inR, (size_t)n * sizeof(float));
            return;
        }
        for (int i = 0; i < n; i += kChunk)
        {
            const int m = std::min(kChunk, n - i);
            processChunk(inL + i, inR + i, outL + i, outR + i, m);
        }
    }

private:
    inline float white() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return (float)(int32_t)rng_ * (1.0f / 2147483648.0f); }

    void processChunk(const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const int voice = std::clamp((int)std::lround(set_.v[orgp::kVoice]), 0, 8);
        const float dry = clampf(set_.v[orgp::kDry] * 0.01f, 0.0f, 1.0f);
        const float orgLvl = clampf(set_.v[orgp::kOrgan] * 0.01f, 0.0f, 1.0f);
        const float modP = clampf(set_.v[orgp::kMod] * 0.01f, 0.0f, 1.0f);
        const float clickP = clampf(set_.v[orgp::kClick] * 0.01f, 0.0f, 1.0f);
        const float tone = clampf(set_.v[orgp::kTone] * 0.01f, 0.0f, 1.0f);
        const float drvP = clampf(set_.v[orgp::kDrive] * 0.01f, 0.0f, 1.0f);
        const float rotP = clampf(set_.v[orgp::kRotary] * 0.01f, 0.0f, 1.0f);
        const float attP = clampf(set_.v[orgp::kAttack] * 0.01f, 0.0f, 1.0f);
        const float susP = clampf(set_.v[orgp::kSustain] * 0.01f, 0.0f, 1.0f);
        const float spr = clampf(set_.v[orgp::kSpread] * 0.01f, 0.0f, 1.0f);
        const float lvl = std::pow(10.0f, clampf(set_.v[orgp::kLevel], -24.0f, 12.0f) * 0.05f);
        const bool bend = set_.v[orgp::kBend] >= 0.5f;
        const float bSlip = bend ? clampf(set_.v[orgp::kBSlip] * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float bBleed = bend ? clampf(set_.v[orgp::kBBleed] * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float bArc = bend ? clampf(set_.v[orgp::kBArc] * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float bClock = bend ? clampf(set_.v[orgp::kBClock] * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float bHum = bend ? clampf(set_.v[orgp::kBHum] * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float bCross = bend ? clampf(set_.v[orgp::kBCross] * 0.01f, 0.0f, 1.0f) : 0.0f;
        const int bWheels = bend ? std::clamp((int)std::lround(set_.v[orgp::kBWheels]), 0, 2) : 0;

        // 9 authentic drawbar registrations (16', 5-1/3', 8', 4', 2-2/3', 2', 1-3/5', 1-1/3', 1')
        static const float kRegs[9][kNumDrawbars] = {
            { 0.72f, 0.42f, 0.85f, 0.68f, 0.36f, 0.28f, 0.14f, 0.08f, 0.06f }, // 1 FAT & FULL
            { 0.78f, 0.55f, 0.88f, 0.12f, 0.08f, 0.00f, 0.00f, 0.00f, 0.00f }, // 2 JAZZ (888000000 + 3rd perc)
            { 0.62f, 0.32f, 0.78f, 0.68f, 0.45f, 0.55f, 0.42f, 0.48f, 0.52f }, // 3 GOSPEL (rich upper drawbars)
            { 0.70f, 0.56f, 0.82f, 0.66f, 0.50f, 0.42f, 0.30f, 0.24f, 0.22f }, // 4 CLASSIC ROCK
            { 0.92f, 0.62f, 0.72f, 0.20f, 0.08f, 0.00f, 0.00f, 0.00f, 0.00f }, // 5 BOTTOM END
            { 0.10f, 0.00f, 0.88f, 0.82f, 0.12f, 0.36f, 0.00f, 0.00f, 0.14f }, // 6 OCTAVES
            { 0.82f, 0.36f, 0.78f, 0.62f, 0.42f, 0.48f, 0.34f, 0.28f, 0.36f }, // 7 CATHEDRAL (pipe organ)
            { 0.22f, 0.15f, 0.80f, 0.65f, 0.48f, 0.46f, 0.38f, 0.32f, 0.28f }, // 8 COMBO 60s (reedy transistor)
            { 0.28f, 0.00f, 0.82f, 0.45f, 0.20f, 0.22f, 0.18f, 0.14f, 0.08f }, // 9 BELL ORGAN (EP + organ chime)
        };
        static const float kTrim[9] = { 0.88f, 1.04f, 0.88f, 0.90f, 0.98f, 0.92f, 0.86f, 0.76f, 0.64f };

        BankCtl bc;
        for (int d = 0; d < kNumDrawbars; ++d) bc.bar[d] = kRegs[voice][d];
        bc.attack = 0.003f + 0.45f * attP * attP;
        bc.bleed = bBleed;
        bc.slip = bSlip;

        // Per-voice MOD and CLICK functions (exact B9 manual behavior)
        int modType = 0; // 0 chorus, 1 tremolo, 2 vibrato
        float modRate = modP > 0.01f ? (0.45f + 7.2f * modP * modP) : 0.0f;
        float modDepth = modP > 0.01f ? 0.68f : 0.0f;
        float clickNoise = 0.0f;
        float extraDrive = 0.0f;
        float chMix = 0.12f + 0.38f * susP;
        float chFb = 0.22f + 0.54f * susP;

        if (voice <= 5) // 1..6: Chorus + Key Click & Harmonic Percussion
        {
            modType = 0;
            bc.percAmt = (voice == 1 ? 1.05f : 0.70f) * clickP;
            bc.percDecay = voice == 1 ? 0.11f : 0.065f;
            bc.percThird = (voice == 1 || voice == 2 || voice == 5);
            clickNoise = clickP * 0.45f;
            if (voice == 3) extraDrive = 0.35f; // Classic Rock grit
        }
        else if (voice == 6) // 7 CATHEDRAL: Pipe Tremolo (Mod = rate, Click = depth) + Cathedral Hall
        {
            modType = 1;
            modRate = modP > 0.01f ? (0.8f + 6.5f * modP) : 0.0f;
            modDepth = clickP;
            chMix = 0.48f + 0.25f * susP;
            chFb = 0.58f + 0.24f * susP;
        }
        else if (voice == 7) // 8 COMBO 60s: Transistor Vibrato (Mod = speed, Click = depth)
        {
            modType = 2;
            modRate = modP > 0.01f ? (2.2f + 6.8f * modP) : 0.0f;
            modDepth = clickP;
            extraDrive = 0.18f;
        }
        else // 9 BELL ORGAN: Tremolo (Mod = speed) + Chime/Bell Mix (Click = bell amount)
        {
            modType = 1;
            modRate = modP > 0.01f ? (1.2f + 7.2f * modP) : 0.0f;
            modDepth = modP > 0.01f ? 0.55f : 0.0f;
            bc.bellMode = true;
            bc.percAmt = 0.92f * clickP;
            bc.percDecay = 0.24f;
            chMix = 0.24f + 0.34f * susP;
        }

        float mono[kChunk], L[kChunk], R[kChunk];
        const float kInRms = 1.0f - std::exp(-1.0f / (0.085f * fs_));
        for (int i = 0; i < n; ++i)
        {
            L[i] = clean(inL[i]); R[i] = clean(inR[i]);
            mono[i] = 0.5f * (L[i] + R[i]);
            const float p2 = 0.5f * (L[i] * L[i] + R[i] * R[i]);
            inPow_ += kInRms * (p2 - inPow_);
        }

        BankOut bo[kChunk];
        bank_.process(*t_, bc, mono, bo, n);

        const float totalDrive = clampf(drvP + extraDrive + (bWheels == 2 ? 0.36f : 0.0f), 0.0f, 1.35f);
        const float drvGain = 1.0f + 7.5f * totalDrive * totalDrive;
        const float drvTrim = 1.0f / std::pow(drvGain, 0.78f);

        const bool toneOn = std::fabs(tone - 0.5f) > 0.01f;
        const float lpA = tone < 0.5f ? (1.0f - std::exp(-2.0f * kPi * (700.0f * std::pow(18.0f, tone * 2.0f)) / fs_))
                                      : (1.0f - std::exp(-2.0f * kPi * 2400.0f / fs_));
        const float shelf = tone > 0.5f ? (tone - 0.5f) * 2.0f * 1.45f : 0.0f;

        const float clkStep = bClock > 0.0f ? std::pow(2.0f, -4.6f * bClock) * 0.72f : 0.0f;
        const int crossDelay = std::min(kCrossMax - 4, (int)(0.045f * fs_));
        const float crossFb = 0.50f * bCross, crossMix = 0.68f * bCross;
        const float humAmt = bHum * 0.012f;

        const float norm = 1.0f / std::max(1.0f, std::sqrt(dry * dry + orgLvl * orgLvl));
        const float dryG = dry * norm, effG = orgLvl * norm;
        const float engStep = 1.0f / (0.020f * fs_);
        const float engGoal = set_.v[orgp::kEngage] >= 0.5f ? 1.0f : 0.0f;
        const float kWetPow = 1.0f - std::exp(-1.0f / (0.085f * fs_));
        const float kGovAtk = 1.0f - std::exp(-1.0f / (0.015f * fs_));
        const float kGovRel = 1.0f - std::exp(-1.0f / (0.160f * fs_));

        for (int i = 0; i < n; ++i)
        {
            // Woody key-click impulse gated strictly by per-band note onset (zero idle noise!)
            const float clickImp = clickNoise > 0.0f ? clickBp_.bp(white() * std::min(0.6f, bo[i].onset * 5.0f)) * clickNoise : 0.0f;
            float sig = bo[i].organ + bo[i].perc + clickImp;

            if (voice == 4) sig += 0.35f * lowShelf_.lp(sig);                 // Bottom End sub body
            if (voice == 7) sig = 0.68f * sig + 0.52f * comboBp_.bp(sig);     // Combo 60s nasal reed formant

            // Voice Mod + Stereo Rotary Speaker
            float wL, wR;
            modRot_.tick(sig, bo[i].side, modType, modRate, modDepth, rotP, spr, fs_, wL, wR);

            // Chamber / Cathedral sustain tail
            float rL, rR;
            chamber_.tick(wL, wR, clampf(chFb, 0.15f, 0.85f), voice == 6 ? 0.32f : 0.45f, rL, rR);
            wL = wL * (1.0f - 0.32f * chMix) + rL * chMix;
            wR = wR * (1.0f - 0.32f * chMix) + rR * chMix;

            // Tube Preamp Drive (ADAA)
            if (totalDrive > 0.01f)
            {
                wL = driveL_.tick(wL * drvGain) * drvTrim;
                wR = driveR_.tick(wR * drvGain) * drvTrim;
            }

            // Master Tone tilt
            if (toneOn)
            {
                toneLpL_ += lpA * (wL - toneLpL_); toneLpR_ += lpA * (wR - toneLpR_);
                if (tone < 0.5f) { wL = toneLpL_; wR = toneLpR_; }
                else { wL += shelf * (wL - toneLpL_); wR += shelf * (wR - toneLpR_); }
            }

            // BENT mods (strictly gated on bend -> bit-identical when Off!)
            if (bend)
            {
                if (bWheels == 1) // Worn caps
                {
                    toneLpL_ += 0.16f * (wL - toneLpL_); toneLpR_ += 0.16f * (wR - toneLpR_);
                    wL = toneLpL_; wR = toneLpR_;
                }
                if (bArc > 0.0f)
                {
                    const float g = 1.0f + 4.5f * bArc;
                    const float sigScale = std::min(1.0f, std::sqrt(inPow_) * 6.0f);
                    const float crack = (bo[i].onset > 0.01f ? white() * bArc * 0.16f * sigScale : 0.0f);
                    const float invG = 1.0f / (1.0f + 0.72f * (g - 1.0f));
                    wL = std::tanh((wL + crack) * g) * invG;
                    wR = std::tanh((wR + crack) * g) * invG;
                }
                if (clkStep > 0.0f)
                {
                    holdClock_ += clkStep;
                    if (holdClock_ >= 1.0f) { holdClock_ -= (float)(int)holdClock_; holdL_ = wL; holdR_ = wR; }
                    wL = holdL_; wR = holdR_;
                }
                if (crossMix > 0.0f)
                {
                    const int rp = (crossPos_ - crossDelay + kCrossMax) & (kCrossMax - 1);
                    const float cl = crossL_[rp], cr = crossR_[rp];
                    crossL_[crossPos_] = clampf(wL + cr * crossFb, -2.0f, 2.0f);
                    crossR_[crossPos_] = clampf(wR + cl * crossFb, -2.0f, 2.0f);
                    wL = wL * 0.85f + cl * crossMix * 0.6f;
                    wR = wR * 0.85f + cr * crossMix * 0.6f;
                    crossPos_ = (crossPos_ + 1) & (kCrossMax - 1);
                }
                if (humAmt > 0.0f)
                {
                    humPh_ += 2.0f * kPi * 60.0f / fs_; if (humPh_ > 2.0f * kPi) humPh_ -= 2.0f * kPi;
                    const float hGate = std::min(1.0f, std::sqrt(inPow_) * 8.0f);
                    const float h = humAmt * hGate * (fastSin(humPh_) + 0.35f * fastSin(humPh_ * 2.0f));
                    wL += h; wR += h;
                }
            }

            // DC block + per-voice trim + wet-level governor
            const float dL = wL - dcXL_ + 0.997f * dcYL_; dcXL_ = wL; dcYL_ = dL;
            const float dR = wR - dcXR_ + 0.997f * dcYR_; dcXR_ = wR; dcYR_ = dR;
            wL = dL * kTrim[voice]; wR = dR * kTrim[voice];

            const float wp2 = 0.5f * (wL * wL + wR * wR);
            wetPow_ += kWetPow * (wp2 - wetPow_);
            const float targetGov = (wetPow_ > inPow_ * 0.92f && wetPow_ > 1.0e-10f)
                                    ? std::sqrt(std::max(inPow_ * 0.92f, 1.0e-11f) / wetPow_) : 1.0f;
            gov_ += (targetGov < gov_ ? kGovAtk : kGovRel) * (std::min(1.0f, targetGov) - gov_);
            wL *= gov_; wR *= gov_;

            float el = (L[i] * dryG + wL * effG) * lvl;
            float er = (R[i] * dryG + wR * effG) * lvl;
            auto ceilSoft = [](float x) {
                const float ax = std::fabs(x);
                if (ax <= 0.78f) return x;
                const float s = x > 0.0f ? 1.0f : -1.0f;
                return s * (0.78f + 0.11f * std::tanh((ax - 0.78f) / 0.11f));
            };
            el = ceilSoft(el); er = ceilSoft(er);

            engMix_ = clampf(engMix_ + (engGoal > engMix_ ? engStep : -engStep), 0.0f, 1.0f);
            if (engMix_ >= 1.0f) { outL[i] = el; outR[i] = er; }
            else { outL[i] = L[i] + (el - L[i]) * engMix_; outR[i] = R[i] + (er - R[i]) * engMix_; }
        }
    }

    static constexpr int kCrossMax = 8192;
    Tables common_[2], other_;
    const Tables* t_ = nullptr;
    DrawbarBank bank_;
    OrganModRotary modRot_;
    OrganChamber chamber_;
    AdaaDrive driveL_, driveR_;
    Svf clickBp_, comboBp_, lowShelf_;
    Settings set_;
    float fs_ = 44100.0f;
    float crossL_[kCrossMax] = {}, crossR_[kCrossMax] = {};
    int crossPos_ = 0;
    float toneLpL_ = 0, toneLpR_ = 0, inPow_ = 0, wetPow_ = 0, gov_ = 1.0f, engMix_ = 1.0f;
    float humPh_ = 0, holdClock_ = 0, holdL_ = 0, holdR_ = 0;
    float dcXL_ = 0, dcYL_ = 0, dcXR_ = 0, dcYR_ = 0;
    uint32_t rng_ = 0xb9049a1u;
    bool first_ = true;
};

}  // namespace org
