#include "BugoutPagesActivity.h"

#include "InkMuxBuild.h"
#if INKMUX_BUGOUT

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "SdCardFontSystem.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#if CROSSINK_SCALABLE_FONTS
#include <ScalableBuiltins.h>
#endif

constexpr uint8_t BugoutLayout::kPoints[];

namespace {

constexpr int kButtonHeight = 56;
constexpr int kButtonGap = 16;

// Everything around the card text, worked out the same way for drawing and for the self-check.
struct Frame {
  Rect header, body, prev, next;
  int headingTop = 0, labelTop = 0, footerTop = 0;
  std::vector<std::string> headingLines, footerLines;
};

Frame frameFor(const GfxRenderer& renderer, const MappedInputManager& input, const BugoutPagesSpec& spec) {
  Frame f;
  auto& theme = UITheme::getInstance();
  const auto& metrics = theme.getMetrics();
  const Rect safe = theme.getScreenSafeArea(renderer, !input.hasTouch(), false);
  const int x = safe.x + metrics.contentSidePadding;
  const int w = std::max(1, safe.width - 2 * metrics.contentSidePadding);
  const int gap = metrics.verticalSpacing;
  const int line12 = std::max(1, renderer.getLineHeight(UI_12_FONT_ID));
  const int line10 = std::max(1, renderer.getLineHeight(UI_10_FONT_ID));

  f.header = TouchHeaderBackButton::headerRect(renderer, input);
  int y = f.header.y + f.header.height + gap;
  f.headingTop = y;
  bugoutWrap(renderer, UI_12_FONT_ID, spec.heading, w, f.headingLines, EpdFontFamily::BOLD);
  y += static_cast<int>(f.headingLines.size()) * line12 + gap / 2;
  f.labelTop = y;
  y += line12 + gap;

  const int bottom = safe.y + safe.height - gap;
  const int buttonsTop = bottom - kButtonHeight;
  const int half = (w - kButtonGap) / 2;
  f.prev = Rect{x, buttonsTop, half, kButtonHeight};
  f.next = Rect{x + w - half, buttonsTop, half, kButtonHeight};
  bugoutWrap(renderer, UI_10_FONT_ID, spec.footer, w, f.footerLines);
  f.footerTop = buttonsTop - gap - static_cast<int>(f.footerLines.size()) * line10;
  f.body = Rect{x, y, w, std::max(1, f.footerTop - gap - y)};
  return f;
}

}  // namespace

// ---- wrapping and layout ------------------------------------------------------------------------------------------

void bugoutWrap(const GfxRenderer& renderer, const int fontId, const std::string& text, const int width,
                std::vector<std::string>& out, const EpdFontFamily::Style style) {
  std::string line, test;
  size_t i = 0;
  const size_t n = text.size();
  while (i < n) {
    while (i < n && text[i] == ' ') ++i;
    if (i >= n) break;
    size_t end = text.find(' ', i);
    if (end == std::string::npos) end = n;
    const std::string word = text.substr(i, end - i);
    i = end;
    test = line.empty() ? word : line + " " + word;
    if (renderer.getTextWidth(fontId, test.c_str(), style) <= width) {
      line = test;
      continue;
    }
    if (!line.empty()) out.push_back(line);
    line.clear();
    if (renderer.getTextWidth(fontId, word.c_str(), style) <= width) {
      line = word;
      continue;
    }
    // A word wider than the page: split it between characters, keeping every one.
    size_t start = 0;
    while (start < word.size()) {
      size_t cut = start;
      size_t fit = start;
      while (cut < word.size()) {
        size_t next = cut + 1;
        while (next < word.size() && (static_cast<unsigned char>(word[next]) & 0xC0) == 0x80) ++next;
        if (renderer.getTextWidth(fontId, word.substr(start, next - start).c_str(), style) > width && fit > start)
          break;
        fit = next;
        cut = next;
      }
      if (fit >= word.size()) {
        line = word.substr(start);
        break;
      }
      out.push_back(word.substr(start, fit - start));
      start = fit;
    }
  }
  if (!line.empty()) out.push_back(line);
}

int BugoutLayout::fontFor(const uint8_t points) {
#if CROSSINK_SCALABLE_FONTS
  return scalableBuiltinReaderFontId(SETTINGS.fontFamily == CrossPointSettings::BITTER ? 1 : 0, points);
#else
  return points >= 16 ? LEXENDDECA_16_FONT_ID : points >= 14 ? LEXENDDECA_14_FONT_ID : LEXENDDECA_12_FONT_ID;
#endif
}

int BugoutLayout::lineHeight(const uint8_t points) const {
  return std::max(1, renderer.getLineHeight(fontFor(points)));
}

void BugoutLayout::lines(const BugoutScreen& screen, const uint8_t points, std::vector<std::string>& out) const {
  out.clear();
  const int font = fontFor(points);
  for (size_t p = 0; p < screen.paras.size(); ++p) {
    if (p > 0) out.emplace_back();  // paragraph gap
    if (screen.bullets) {
      // "• " before the first line; the following lines line up with the text after it.
      const std::string bullet = "\xE2\x80\xA2 ";
      const int indent = renderer.getTextWidth(font, bullet.c_str());
      std::vector<std::string> wrapped;
      bugoutWrap(renderer, font, screen.paras[p], width - indent, wrapped);
      for (size_t l = 0; l < wrapped.size(); ++l) out.push_back((l == 0 ? bullet : std::string("\t")) + wrapped[l]);
    } else {
      bugoutWrap(renderer, font, screen.paras[p], width, out);
    }
  }
}

int BugoutLayout::linesHeight(const std::vector<std::string>& all, const uint8_t points, const size_t from,
                              const size_t to) const {
  const int lh = lineHeight(points);
  int h = 0;
  for (size_t i = from; i < to; ++i) h += all[i].empty() ? lh / 2 : lh;
  return h;
}

void BugoutLayout::layout(const BugoutScreen& screen, const uint16_t index, std::vector<BugoutPage>& out) const {
  std::vector<std::string> all;
  for (const uint8_t points : kPoints) {
    lines(screen, points, all);
    if (linesHeight(all, points, 0, all.size()) <= height || points == kPoints[sizeof(kPoints) - 1]) {
      // Fits whole, or the smallest size: split into as many pages as it needs, at line boundaries.
      std::vector<BugoutPage> parts;
      size_t from = 0;
      while (from < all.size() || parts.empty()) {
        size_t to = from;
        while (to < all.size() && linesHeight(all, points, from, to + 1) <= height) ++to;
        if (to == from && to < all.size()) ++to;  // a single line taller than the page still moves on
        BugoutPage page;
        page.screen = index;
        page.points = points;
        page.firstLine = static_cast<uint16_t>(from);
        page.lineCount = static_cast<uint16_t>(to - from);
        parts.push_back(page);
        from = to;
        while (from < all.size() && all[from].empty()) ++from;  // no page starts with a gap
        if (from >= all.size()) break;
      }
      for (size_t p = 0; p < parts.size(); ++p) {
        parts[p].part = static_cast<uint8_t>(p);
        parts[p].parts = static_cast<uint8_t>(parts.size());
        out.push_back(parts[p]);
      }
      return;
    }
  }
}

// ---- the activity -------------------------------------------------------------------------------------------------

BugoutPagesActivity::BugoutPagesActivity(GfxRenderer& renderer, MappedInputManager& input, BugoutPagesSpec spec)
    : Activity("BugoutPages", renderer, input), spec(std::move(spec)) {}

void BugoutPagesActivity::measure(GfxRenderer& renderer, const MappedInputManager& input, const BugoutPagesSpec& spec,
                                  std::vector<BugoutPage>& pages) {
  pages.clear();
  sdFontSystem.ensureBuiltInReaderFont(renderer);  // without the card font loaded, every screen would "fit"
  const Frame f = frameFor(renderer, input, spec);
  const BugoutLayout layout(renderer, f.body.width, f.body.height);
  for (size_t s = 0; s < spec.screens.size(); ++s) layout.layout(spec.screens[s], static_cast<uint16_t>(s), pages);
}

void BugoutPagesActivity::onEnter() {
  Activity::onEnter();
  sdFontSystem.ensureBuiltInReaderFont(renderer);
  layout();
  requestUpdate();
}

void BugoutPagesActivity::layout() {
  width = renderer.getScreenWidth();
  height = renderer.getScreenHeight();
  orientation = renderer.getOrientation();
  Frame f = frameFor(renderer, mappedInput, spec);
  header = f.header;
  body = f.body;
  prevButton = f.prev;
  nextButton = f.next;
  headingTop = f.headingTop;
  labelTop = f.labelTop;
  footerTop = f.footerTop;
  headingLines = std::move(f.headingLines);
  footerLines = std::move(f.footerLines);
  pages.clear();
  const BugoutLayout layout(renderer, body.width, body.height);
  for (size_t s = 0; s < spec.screens.size(); ++s) layout.layout(spec.screens[s], static_cast<uint16_t>(s), pages);
  if (!placed) {
    placed = true;
    for (size_t i = 0; i < pages.size(); ++i) {
      if (pages[i].screen == spec.startScreen) {
        page = i;
        break;
      }
    }
  }
  page = std::min(page, pages.empty() ? size_t{0} : pages.size() - 1);
  loadPage();
}

void BugoutPagesActivity::loadPage() {
  pageLines.clear();
  if (pages.empty()) return;
  const BugoutPage& p = pages[page];
  std::vector<std::string> all;
  LOG_INF("BUG", "Page %u: screen %u at %u pt, %u lines", static_cast<unsigned>(page), p.screen, p.points, p.lineCount);
  BugoutLayout(renderer, body.width, body.height).lines(spec.screens[p.screen], p.points, all);
  for (size_t i = p.firstLine; i < static_cast<size_t>(p.firstLine + p.lineCount) && i < all.size(); ++i)
    pageLines.push_back(all[i]);
}

void BugoutPagesActivity::turn(const int direction) {
  RenderLock lock;
  if (direction < 0) {
    if (page == 0) return;
    --page;
  } else {
    if (page + 1 >= pages.size()) return;
    ++page;
  }
  loadPage();
  requestUpdate();
}

void BugoutPagesActivity::loop() {
  if (width != renderer.getScreenWidth() || height != renderer.getScreenHeight() ||
      orientation != renderer.getOrientation()) {
    RenderLock lock;
    layout();
    requestUpdate();
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      TouchHeaderBackButton::wasTapped(mappedInput, header)) {
    finish();
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    const auto inside = [&](const Rect& r) { return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height; };
    if (inside(nextButton)) {
      turn(1);
    } else if (inside(prevButton)) {
      turn(-1);
    } else if (y >= body.y && y < body.y + body.height) {
      turn(x >= body.x + body.width / 3 ? 1 : -1);  // the right two thirds of the text turn forward
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    turn(1);
    return;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Left) {
    turn(1);
  } else if (swipe == MappedInputManager::SwipeDir::Down || swipe == MappedInputManager::SwipeDir::Right) {
    turn(-1);
  }
  navigator.onNextRelease([this] { turn(1); });
  navigator.onPreviousRelease([this] { turn(-1); });
}

void BugoutPagesActivity::render(RenderLock&&) {
  renderer.clearScreen();
  TouchHeaderBackButton::draw(renderer, header, tr(STR_BUGOUT), false);
  const int line12 = std::max(1, renderer.getLineHeight(UI_12_FONT_ID));
  const int line10 = std::max(1, renderer.getLineHeight(UI_10_FONT_ID));
  for (size_t i = 0; i < headingLines.size(); ++i)
    renderer.drawText(UI_12_FONT_ID, body.x, headingTop + static_cast<int>(i) * line12, headingLines[i].c_str(), true,
                      EpdFontFamily::BOLD);

  if (!pages.empty()) {
    const BugoutPage& p = pages[page];
    std::string label = spec.screens[p.screen].label;
    if (p.parts > 1) {
      char part[16];
      snprintf(part, sizeof(part), " (%u/%u)", static_cast<unsigned>(p.part + 1), static_cast<unsigned>(p.parts));
      label += part;
    }
    renderer.drawText(UI_12_FONT_ID, body.x, labelTop, label.c_str(), true, EpdFontFamily::BOLD);

    const int font = BugoutLayout::fontFor(p.points);
    const int lh = std::max(1, renderer.getLineHeight(font));
    const int indent = renderer.getTextWidth(font, "\xE2\x80\xA2 ");
    int y = body.y;
    for (const auto& line : pageLines) {
      if (line.empty()) {
        y += lh / 2;
        continue;
      }
      if (line[0] == '\t') {
        renderer.drawText(font, body.x + indent, y, line.c_str() + 1);
      } else {
        renderer.drawText(font, body.x, y, line.c_str());
      }
      y += lh;
    }
  }

  const int gap = UITheme::getInstance().getMetrics().verticalSpacing;
  renderer.drawLine(body.x, footerTop - gap / 2, body.x + body.width - 1, footerTop - gap / 2, true);
  for (size_t i = 0; i < footerLines.size(); ++i)
    renderer.drawText(UI_10_FONT_ID, body.x, footerTop + static_cast<int>(i) * line10, footerLines[i].c_str());

  const auto button = [&](const Rect& r, const char* text) {
    renderer.drawRoundedRect(r.x, r.y, r.width, r.height, 2, 8, true);
    const int tx = r.x + (r.width - renderer.getTextWidth(UI_12_FONT_ID, text)) / 2;
    renderer.drawText(UI_12_FONT_ID, tx, r.y + (r.height - line12) / 2, text);
  };
  if (page > 0) button(prevButton, tr(STR_PREV_PAGE));
  if (page + 1 < pages.size()) button(nextButton, tr(STR_NEXT_PAGE));
  if (!mappedInput.hasTouch()) {
    const auto hints = mappedInput.mapLabels(tr(STR_BACK), tr(STR_NEXT_PAGE), tr(STR_PREV_PAGE), tr(STR_NEXT_PAGE));
    GUI.drawButtonHints(renderer, hints.btn1, hints.btn2, hints.btn3, hints.btn4);
  }
  renderer.displayBuffer();
}

#endif  // INKMUX_BUGOUT
