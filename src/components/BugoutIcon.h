#pragma once

#include <GfxRenderer.h>

#include <algorithm>

// The Bugout rucksack, drawn in code (no bitmap), after the Bugout Kit Android app icon
// (android/app/src/main/res/drawable/ic_fg.xml): a rounded body, a flap, a front pocket and a carry loop on top.
// One colour, so it works on e-paper at 24, 32 and 48 px. Used for the Home entry (UIIcon::Bugout).
__attribute__((noinline)) inline void drawBugoutIcon(const GfxRenderer& renderer, const int x, const int y,
                                                     const int size, const bool black = true) {
  // Design units: the bag is 32 wide and 54 tall (the app icon's 38..70 by 24..78), in a 56-unit box.
  const auto s = [&](const int v) { return std::max(1, v * size / 56); };
  const Color ink = black ? Color::Black : Color::White;
  const Color paper = black ? Color::White : Color::Black;
  const int left = x + (size - s(32)) / 2;
  const int top = y + (size - s(54)) / 2;
  const int bodyTop = top + s(8);  // below the carry loop

  // Carry loop: half a ring standing on the body's top edge.
  const int loop = s(7);
  const int line = std::max(2, size / 14);
  renderer.drawArc(loop, left + s(16), bodyTop, -1, -1, line, black);
  renderer.drawArc(loop, left + s(16), bodyTop, 1, -1, line, black);
  // Body.
  renderer.fillRoundedRect(left, bodyTop, s(32), s(46), s(7), ink);
  // Flap and front pocket, cut out of the body.
  renderer.fillRoundedRect(left + s(4), bodyTop + s(12), s(24), s(8), std::max(1, s(3)), paper);
  renderer.fillRect(left + s(8), bodyTop + s(28), s(16), s(10), !black);
}
