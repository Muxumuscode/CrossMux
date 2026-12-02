#pragma once

#include <algorithm>
#include <cstdint>

// Allocation-free pace math, shared by the reader and native regression tests.
//
// The book's pace is a "recent pace": the first few accepted pages are averaged plainly, then
// each page moves the pace a fixed fraction of the way toward its own time. Time left follows how
// the book is being read now, across sessions, without jumping on one odd page.
struct ReadingPace {
  // Pages averaged plainly before the moving average starts; also the minimum for an estimate.
  static constexpr uint16_t kWarmupSamples = 3;
  // Each page moves the pace 1/kAdaptDivisor of the way toward it (15 reacts faster, 40 is steadier).
  static constexpr uint32_t kAdaptDivisor = 25;
  // A page more than this many times faster or slower than the pace counts as this bound.
  static constexpr uint32_t kOutlierFactor = 3;
  static constexpr uint32_t kMaxMillis = static_cast<uint32_t>(UINT16_MAX) * 1000U;

  static uint32_t sessionAverageMillis(const uint32_t seconds, const uint16_t count) {
    if (count == 0) return 0;
    return static_cast<uint32_t>(
        std::min<uint64_t>((static_cast<uint64_t>(seconds) * 1000U + count / 2U) / count, kMaxMillis));
  }

  // The pace after one more accepted page. `count` is the number of pages already in `paceMillis`.
  static uint32_t nextMillis(const uint32_t paceMillis, const uint16_t count, uint32_t sampleMillis) {
    sampleMillis = std::min(sampleMillis, kMaxMillis);
    if (count == 0 || paceMillis == 0) return sampleMillis;
    if (count < kWarmupSamples) {
      const uint64_t total = static_cast<uint64_t>(paceMillis) * count + sampleMillis;
      return static_cast<uint32_t>((total + (count + 1U) / 2U) / (count + 1U));
    }
    const uint64_t low = paceMillis / kOutlierFactor;
    const uint64_t high = std::min<uint64_t>(static_cast<uint64_t>(paceMillis) * kOutlierFactor, kMaxMillis);
    const int64_t clamped = static_cast<int64_t>(std::clamp<uint64_t>(sampleMillis, low, high));
    const int64_t delta = clamped - static_cast<int64_t>(paceMillis);
    const int64_t half = static_cast<int64_t>(kAdaptDivisor / 2U);
    const int64_t step = (delta >= 0 ? delta + half : delta - half) / static_cast<int64_t>(kAdaptDivisor);
    return static_cast<uint32_t>(std::clamp<int64_t>(static_cast<int64_t>(paceMillis) + step, 1, kMaxMillis));
  }

  // The time-left value to show next, given the one shown now. Reading progress counts it down a
  // minute at a time; a rise (the pace wobbling slower) only shows once it is more than 5% or a
  // minute, whichever is larger. So the readout drifts instead of flickering on every page.
  static uint32_t steadySeconds(const uint32_t shown, const uint32_t fresh) {
    if (shown == 0 || fresh == 0) return fresh;
    if (fresh <= shown) return shown - fresh >= 60U ? fresh : shown;
    return fresh - shown > std::max<uint32_t>(60U, shown / 20U) ? fresh : shown;
  }
};
