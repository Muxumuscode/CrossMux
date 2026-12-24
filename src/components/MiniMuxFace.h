#pragma once

#include <GfxRenderer.h>

#include <algorithm>
#include <cstdint>

// The MiniMux robot's face, drawn in code (no bitmap), after the MiniMux Link app icon and the Buddy mood sheet:
// two tall rounded eyes under flat brows and a small smile. One-colour, so it suits e-paper at any size.
// Used for the Home entry (UIIcon::MiniMux) and on the Ask MiniMux screen.
enum class MiniMuxMood : uint8_t { Idle, Thinking, Answer, Error };

// Draws the face inside a `size` x `size` box at (x, y).
__attribute__((noinline)) inline void drawMiniMuxFace(const GfxRenderer& renderer, const int x, const int y,
                                                      const int size, const MiniMuxMood mood, const bool black = true) {
  // Design units: the face is 46 wide and 42 tall, centred vertically in the box.
  const auto px = [&](const int v) { return x + v * size / 46; };
  const auto py = [&](const int v) { return y + (v + 2) * size / 46; };
  const auto len = [&](const int v) { return std::max(1, v * size / 46); };
  const int line = std::max(2, size / 16);
  const Color ink = black ? Color::Black : Color::White;
  const Color paper = black ? Color::White : Color::Black;
  // A slanted brow: a filled bar from (x1, y1) to (x2, y2), `line` thick.
  const auto brow = [&](const int x1, const int y1, const int x2, const int y2) {
    const int xs[4] = {px(x1), px(x2), px(x2), px(x1)};
    const int ys[4] = {py(y1), py(y2), py(y2) + line, py(y1) + line};
    renderer.fillPolygon(xs, ys, 4, black);
  };

  // Brows: flat when calm; when thinking both tilt the same way with the right one raised, as on the Buddy sheet;
  // after an error they slant down to the middle.
  if (mood == MiniMuxMood::Thinking) {
    brow(1, 4, 15, 7);
    brow(29, 0, 39, 2);
  } else if (mood == MiniMuxMood::Error) {
    brow(1, 0, 15, 3);
    brow(31, 3, 45, 0);
  } else {
    renderer.fillRect(px(1), py(0), len(14), line, black);
    renderer.fillRect(px(31), py(0), len(14), line, black);
  }

  // Eyes: closed happy arcs for an answer, tall when idle, half shut while thinking or after an error.
  for (const int left : {0, 30}) {
    if (mood == MiniMuxMood::Answer) {
      const int radius = len(8);
      const int cx = px(left + 8);
      const int cy = py(24);
      renderer.drawArc(radius, cx, cy, -1, -1, line + 1, black);
      renderer.drawArc(radius, cx, cy, 1, -1, line + 1, black);
      continue;
    }
    const int lift = mood == MiniMuxMood::Thinking && left > 0 ? 4 : 0;  // thinking: the right eye sits higher
    const int top = (mood == MiniMuxMood::Idle ? 8 : 17) - lift;
    const int bottom = 30 - lift;
    const int width = len(16);
    const int height = std::max(2, py(bottom) - py(top));
    renderer.fillRoundedRect(px(left), py(top), width, height, std::min(width, height) * 3 / 8, ink);
    if (size >= 40) {
      renderer.fillRoundedRect(px(left + 3), py(top + 3), len(4), len(3), std::max(1, size / 60), paper);
    }
  }

  // Mouth: a smile, a flat line while thinking, a small frown after an error.
  const int mouth = len(6);
  if (mood == MiniMuxMood::Thinking) {
    renderer.fillRect(px(17), py(37), len(6), line, black);
    // thought bubbles rising up and to the right, above the raised right eye
    renderer.fillRoundedRect(px(37), py(9), len(2), len(2), std::max(1, len(2) / 2), ink);
    renderer.fillRoundedRect(px(40), py(5), len(3), len(3), std::max(1, len(3) / 2), ink);
    renderer.fillRoundedRect(px(43), py(0), len(3), len(3), std::max(1, len(3) / 2), ink);
  } else if (mood == MiniMuxMood::Error) {
    renderer.drawArc(mouth, px(23), py(41), -1, -1, line, black);
    renderer.drawArc(mouth, px(23), py(41), 1, -1, line, black);
  } else {
    renderer.drawArc(mouth, px(23), py(34), -1, 1, line, black);
    renderer.drawArc(mouth, px(23), py(34), 1, 1, line, black);
  }
}

// The Home icon: the idle face.
inline void drawMiniMuxIcon(const GfxRenderer& renderer, const int x, const int y, const int size, const bool black) {
  drawMiniMuxFace(renderer, x, y, size, MiniMuxMood::Idle, black);
}
