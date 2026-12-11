/* SiporaPDF bitmap retention policy. License: GPLv3. */
#pragma once

#include <algorithm>
#include <cstdint>
#include <tuple>

constexpr int kUltraIdleDefaultSeconds = 900;
constexpr int kUltraBackgroundMinSeconds = 5 * 60;
constexpr int kUltraRecoveryMaxSeconds = 60 * 60;

inline uint64_t UltraStandDownAt(uint64_t activity, uint64_t defocused, uint64_t covered, int idleSeconds,
                                 int graceSeconds = kUltraBackgroundMinSeconds) {
    uint64_t deadline = activity + (uint64_t)std::clamp(idleSeconds, 5, kUltraRecoveryMaxSeconds) * 1000;
    const uint64_t background = std::max(defocused, covered);
    if (background) {
        const uint64_t grace = std::clamp(graceSeconds, kUltraBackgroundMinSeconds, kUltraRecoveryMaxSeconds);
        deadline = std::max(deadline, background + grace * 1000);
    }
    return deadline;
}

struct UltraBitmapRank {
    int tabRank;
    uint64_t tabActivity;
    bool usable;
    int side;
    int64_t distance;
    uint64_t lastPaint;

    bool operator<(const UltraBitmapRank& other) const {
        return std::tie(tabRank, tabActivity, usable, side, distance, lastPaint) <
               std::tie(other.tabRank, other.tabActivity, other.usable, other.side, other.distance, other.lastPaint);
    }
};

inline UltraBitmapRank UltraRankBitmap(bool selected, bool primary, uint64_t tabActivity, int first, int last, int page,
                                       bool obsolete, uint64_t lastPaint) {
    const int tabRank = !selected ? 0 : primary ? 2 : 1;
    const int side = page < first ? 0 : page > last ? 1 : 2;
    const int64_t distance = side == 0 ? (int64_t)first - page : side == 1 ? (int64_t)page - last : 0;
    return {tabRank, tabRank == 0 ? tabActivity : 0, !obsolete, side, -distance, lastPaint};
}
