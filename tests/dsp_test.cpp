// dsp_test.cpp - offline DSP verification for Organz.
// SPDX-License-Identifier: MIT
#include "organz_engine.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace org;
using namespace orgp;

static Settings defaults()
{
    Settings s;
    s.v[kLevel] = 0.0f; s.v[kDry] = 50.0f; s.v[kOrgan] = 75.0f; s.v[kMod] = 42.0f; s.v[kClick] = 45.0f;
    s.v[kVoice] = 0.0f; s.v[kEngage] = 1.0f; s.v[kTone] = 50.0f; s.v[kDrive] = 22.0f; s.v[kRotary] = 35.0f;
    s.v[kAttack] = 8.0f; s.v[kSustain] = 30.0f; s.v[kSpread] = 60.0f;
    return s;
}

static void synthChord(std::vector<float>& x, float fs, float secs)
{
    const int n = (int)(fs * secs);
    x.resize((size_t)n);
    static const float f[3] = { 130.81f, 164.81f, 196.00f };
    for (int i = 0; i < n; ++i)
    {
        const float t = (float)i / fs;
        float s = 0.0f;
        for (float hz : f)
            for (int h = 1; h <= 5; ++h) s += std::sin(2.0f * kPi * hz * h * t) / (float)h;
        x[(size_t)i] = s * 0.14f;
    }
}

int main()
{
    const float fs = 44100.0f;
    int fails = 0;
    auto check = [&](bool ok, const char* msg) {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", msg);
        if (!ok) ++fails;
    };

    std::vector<float> in;
    synthChord(in, fs, 2.0f);
    const int N = (int)in.size();

    // 1. Bypass bit-exact
    {
        auto eng = std::make_unique<Engine>();
        Settings s = defaults(); s.v[kEngage] = 0.0f;
        eng->set(s); eng->reset();
        std::vector<float> oL(N), oR(N);
        for (int i = 0; i < N; i += 128)
        {
            const int m = std::min(128, N - i);
            eng->process(in.data() + i, in.data() + i, oL.data() + i, oR.data() + i, m);
        }
        bool exact = true;
        for (int i = 0; i < N; ++i) if (oL[i] != in[i] || oR[i] != in[i]) { exact = false; break; }
        check(exact, "Bypass is bit-exact");
    }

    // 2. All 9 voices finite, bounded, audible
    {
        bool allOk = true;
        for (int v = 0; v < 9; ++v)
        {
            auto eng = std::make_unique<Engine>();
            Settings s = defaults(); s.v[kVoice] = (float)v; s.v[kDry] = 0.0f; s.v[kOrgan] = 100.0f;
            eng->set(s); eng->reset();
            std::vector<float> oL(N), oR(N);
            for (int i = 0; i < N; i += 128)
            {
                const int m = std::min(128, N - i);
                eng->process(in.data() + i, in.data() + i, oL.data() + i, oR.data() + i, m);
            }
            double sq = 0.0; float pk = 0.0f;
            for (int i = N / 4; i < N; ++i)
            {
                if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) allOk = false;
                pk = std::max(pk, std::max(std::fabs(oL[i]), std::fabs(oR[i])));
                sq += 0.5 * (oL[i] * oL[i] + oR[i] * oR[i]);
            }
            const double rms = std::sqrt(sq / (double)(N - N / 4));
            if (rms < 0.02 || pk > 0.92f) allOk = false;
        }
        check(allOk, "All 9 voices produce finite, bounded, audible audio (wet-only)");
    }

    // 3. Bend Off bit-identical across all 9 voices
    {
        bool same = true;
        for (int v = 0; v < 9; ++v)
        {
            auto e1 = std::make_unique<Engine>();
            auto e2 = std::make_unique<Engine>();
            Settings s1 = defaults(); s1.v[kVoice] = (float)v;
            Settings s2 = s1;
            s2.v[kBSlip] = 80; s2.v[kBBleed] = 75; s2.v[kBArc] = 70; s2.v[kBClock] = 65;
            s2.v[kBHum] = 60; s2.v[kBCross] = 85; s2.v[kBWheels] = 2; s2.v[kBend] = 0;
            e1->set(s1); e1->reset(); e2->set(s2); e2->reset();
            std::vector<float> aL(4096), aR(4096), bL(4096), bR(4096);
            e1->process(in.data(), in.data(), aL.data(), aR.data(), 4096);
            e2->process(in.data(), in.data(), bL.data(), bR.data(), 4096);
            for (int i = 0; i < 4096; ++i) if (aL[i] != bL[i] || aR[i] != bR[i]) { same = false; break; }
        }
        check(same, "Bend Off is bit-identical to stock across all 9 voices");
    }

    // 4. Worst-case BENT bounded & CPU
    {
        auto eng = std::make_unique<Engine>();
        Settings s = defaults(); s.v[kVoice] = 6.0f; s.v[kBend] = 1.0f;
        s.v[kBSlip] = 100; s.v[kBBleed] = 100; s.v[kBArc] = 100; s.v[kBClock] = 80;
        s.v[kBHum] = 50; s.v[kBCross] = 100; s.v[kBWheels] = 2;
        eng->set(s); eng->reset();
        std::vector<float> oL(N), oR(N);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; i += 128)
        {
            const int m = std::min(128, N - i);
            eng->process(in.data() + i, in.data() + i, oL.data() + i, oR.data() + i, m);
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const double cpuPct = (ms / 2000.0) * 100.0;
        float pk = 0.0f; bool fin = true;
        for (int i = 0; i < N; ++i) { if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) fin = false; pk = std::max(pk, std::max(std::fabs(oL[i]), std::fabs(oR[i]))); }
        std::printf("    Worst-case BENT CPU: %.2f%% of 1 PC core, peak %.3f\n", cpuPct, pk);
        check(fin && pk <= 0.92f && cpuPct < 15.0, "Max BENT stays finite, bounded, and low CPU");
    }

    std::printf("Organz DSP tests: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails ? 1 : 0;
}
