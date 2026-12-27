// organz_params.h - Organz parameter indices (permanent identity once released).
// SPDX-License-Identifier: MIT
#pragma once

namespace orgp {

enum ParamIndex {
    kLevel = 0,       // Output trim (-24 .. +12 dB, harmless param 0)
    kDry,             // DRY VOL (0 .. 100 %)
    kOrgan,           // ORGAN VOL (0 .. 100 %)
    kMod,             // MOD: Chorus / Tremolo / Vibrato speed (0 = Off)
    kClick,           // CLICK: Key-click & percussion (Cathedral: trem depth, Combo 60s: vib depth, Bell: bell mix)
    kVoice,           // 9-way rotary voice selector
    kEngage,          // Footswitch bypass (false = bit-exact dry)
    kTone,            // OURS: master tilt EQ
    kDrive,           // OURS: warm tube preamp grit (ADAA)
    kRotary,          // OURS: stereo horn/drum rotary cab depth
    kAttack,          // OURS: polyphonic organ swell / onset
    kSustain,         // OURS: organ hold / chamber tail
    kSpread,          // OURS: mono-safe stereo width
    // BENT (GC-146): inert when kBend is false (bit-identical to stock)
    kBSlip,           // Tonewheel motor drag & belt sag
    kBBleed,          // Tonewheel leakage / crosstalk ghost
    kBArc,            // Dirty busbar contact crackle & grit
    kBClock,          // DAC clock drop / metallic aliasing
    kBHum,            // 60 Hz transformer hum & motor whine
    kBCross,          // Cross-drawbar feedback resonance
    kBWheels,         // Stock / Worn / Hot
    kBend,            // BENT master toggle
    kNumParams
};

}  // namespace orgp
