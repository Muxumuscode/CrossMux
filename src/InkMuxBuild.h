#pragma once

#include <I18n.h>

// InkMux has two builds from this one repository (2026-12-24):
// - InkMux (env:lilygo): the public firmware, for anyone with a LilyGo T5.
// - InkMux Prime (env:lilygo-prime, -DINKMUX_PRIME=1): the owner's personal build. It adds what only works with the
//   owner's own services: MiniMux, the reading companion backed by a private brain (Ask MiniMux, the sleep sync,
//   the story memory, the Previously page and Settings > MiniMux). Its update file has its own name (OtaUpdater).
// Prime-only code is compiled in both builds and hidden in the public one, so each CrossInk release is merged once.
#ifndef INKMUX_PRIME
#define INKMUX_PRIME 0
#endif

// Bugout Ink (2026-12-26): the Bugout Kit emergency cards (activities/bugout). LilyGo T5 builds only for now: the
// card files are read whole into PSRAM, and the X4's app slot has no room left.
#if defined(FREEINK_DEVICE_LILYGO) && FREEINK_DEVICE_LILYGO
#define INKMUX_BUGOUT 1
#else
#define INKMUX_BUGOUT 0
#endif

namespace inkmux {
inline constexpr bool kPrime = INKMUX_PRIME != 0;

// The name on the boot and sleep screens. Not translated; other readers built from this repository stay CrossInk.
inline const char* productName() {
#if defined(FREEINK_DEVICE_LILYGO) && FREEINK_DEVICE_LILYGO
  return kPrime ? "InkMux Prime" : "InkMux";
#else
  return tr(STR_CROSSINK);
#endif
}
}  // namespace inkmux
