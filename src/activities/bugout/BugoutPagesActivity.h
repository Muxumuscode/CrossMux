#pragma once

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"
#include "util/ButtonNavigator.h"

// One screenful of a Bugout card (a step, the "Don't" list, ...) before it is laid out on the page.
struct BugoutScreen {
  std::string label;               // "Step 2 of 7", drawn bold above the text
  std::vector<std::string> paras;  // the card's own text, word for word
  bool bullets = false;            // paras are list items
};

struct BugoutPagesSpec {
  std::string heading;  // the card's title, drawn in full (wrapped, never cut)
  std::string footer;   // the cards' date and that no doctor has reviewed them
  std::vector<BugoutScreen> screens;
  uint16_t startScreen = 0;  // the screen to open on (testing shortcut only; normally the first)
};

// Where one screen landed: its font size and, when even the smallest size needs more than one page, which part.
struct BugoutPage {
  uint16_t screen = 0;
  uint8_t points = 0;
  uint8_t part = 0, parts = 1;
  uint16_t firstLine = 0, lineCount = 0;
};

// Lays the screens out in the largest of the card sizes that fits each one whole. Text is wrapped and never
// shortened: a screen too long for the smallest size goes on over more pages ("continued"), so nothing is cut off.
class BugoutLayout {
 public:
  static constexpr uint8_t kPoints[] = {18, 16, 14, 12};

  BugoutLayout(const GfxRenderer& renderer, int bodyWidth, int bodyHeight)
      : renderer(renderer), width(bodyWidth), height(bodyHeight) {}
  // Pages of one screen, appended to `out`.
  void layout(const BugoutScreen& screen, uint16_t index, std::vector<BugoutPage>& out) const;
  // The wrapped lines of a screen at `points`; empty strings are paragraph gaps (half a line).
  void lines(const BugoutScreen& screen, uint8_t points, std::vector<std::string>& out) const;
  int lineHeight(uint8_t points) const;
  static int fontFor(uint8_t points);

 private:
  const GfxRenderer& renderer;
  int width, height;
  int linesHeight(const std::vector<std::string>& lines, uint8_t points, size_t from, size_t to) const;
};

// Wraps UTF-8 text at spaces to `width`, breaking a word only when it alone is wider. Never drops a character.
void bugoutWrap(const GfxRenderer& renderer, int fontId, const std::string& text, int width,
                std::vector<std::string>& out, EpdFontFamily::Style style = EpdFontFamily::REGULAR);

class BugoutPagesActivity final : public Activity {
 public:
  BugoutPagesActivity(GfxRenderer& renderer, MappedInputManager& input, BugoutPagesSpec spec);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

  // Lays out every screen of `spec` for this display, as the activity would. For the self-check: how many screens
  // needed a smaller size or more than one page.
  static void measure(GfxRenderer& renderer, const MappedInputManager& input, const BugoutPagesSpec& spec,
                      std::vector<BugoutPage>& pages);

 private:
  BugoutPagesSpec spec;
  std::vector<BugoutPage> pages;
  std::vector<std::string> headingLines, footerLines, pageLines;
  size_t page = 0;
  bool placed = false;
  int width = 0, height = 0;
  GfxRenderer::Orientation orientation = GfxRenderer::Orientation::Portrait;
  Rect header, body, prevButton, nextButton;
  int headingTop = 0, labelTop = 0, footerTop = 0;
  ButtonNavigator navigator;
  void layout();
  void loadPage();
  void turn(int direction);
};
