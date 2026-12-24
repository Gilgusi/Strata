// Copyright (c) 2026 Niko1221 and the Strata contributors
// SPDX-License-Identifier: MIT
//
// include/strata/core/adapt_tinylfu.hpp - Opt-in S3-FIFO / 2-bit Ghost & Protection filter for the
// adaptive expert cache (STRATA_ADAPT_TINYLFU=1). Uses 1 byte per expert (2-bit saturating
// recurrence counter) to reject 1-burst transient misses and protect warm multi-interval residents,
// while decaying cold residents in 2 intervals so topic shifts adapt without lag.
#pragma once

#include <cstddef>
#include <cstdint>

namespace strata::core {

constexpr float kS3HotThresh   = 1.5f;   // usage_snap >= 1.5 increments recurrence counter (max 3)
constexpr float kS3ColdThresh  = 0.5f;   // usage_snap <  0.5 decrements recurrence counter (min 0)
constexpr float kS3FirstBurst  = 4.5f;   // unseen candidate needs strong burst; repeat candidates enter at 2.0
constexpr float kS3VictBonus   = 1.50f;  // victim protection per recurrence level above 1
constexpr float kS3GhostBonus  = 0.75f;  // priority boost for repeat (ghost-hit) candidates

// Update 2-bit recurrence counters after snapshotting usage_snap.
inline void s3fifo_update(uint8_t* freq, const float* usage_snap, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        uint8_t f = freq[i];
        if (usage_snap[i] >= kS3HotThresh) {
            if (f < 3) ++f;
        } else if (usage_snap[i] < kS3ColdThresh) {
            if (f > 0) --f;
        }
        freq[i] = f;
    }
}

// Ghost-filtered admission: repeat candidates admit at u >= 2.0; brand-new 1-burst transients need u >= 3.0.
inline bool s3fifo_admit_cand(float u, uint8_t freq_before) {
    return u >= (freq_before > 0 ? 2.0f : kS3FirstBurst);
}

inline float s3fifo_cand_score(float u, uint8_t freq_before) {
    return u + (freq_before > 0 ? kS3GhostBonus : 0.0f);
}

inline float s3fifo_vict_score(float u, uint8_t freq_after) {
    return u + (freq_after >= 2 ? kS3VictBonus * (float)(freq_after - 1) : 0.0f);
}

}  // namespace strata::core
