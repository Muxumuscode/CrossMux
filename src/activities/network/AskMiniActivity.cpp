#include "AskMiniActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <KOReaderSyncClient.h>
#include <Logging.h>
#include <Memory.h>
#include <MiniMux.h>
#include <SecureHttpClient.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "activities/ActivityManager.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "minimux/AskMini.h"
#include "network/WifiUtils.h"

namespace {
// The brain answers in a few seconds; a cold Worker plus the model can take much longer.
constexpr uint32_t REQUEST_TIMEOUT_MS = 60000;
constexpr int BODY_FONT = UI_12_FONT_ID;

void wifiOff() {
  WiFi.disconnect(false);
  delay(100);
  WiFi.mode(WIFI_OFF);
  delay(100);
}
}  // namespace

AskMiniActivity::AskMiniActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const Mode mode,
                                 const uint32_t origin)
    : Activity("AskMini", renderer, mappedInput), mode(mode), origin(origin) {}

void AskMiniActivity::onEnter() {
  Activity::onEnter();

  if (mode == Mode::Handoff) {
    // The caller saved the request; the reader's onExit() has run by now.
    restartArmed = silentRestartToNetwork(NetworkBootTarget::ASK_MINI, origin);
    if (!restartArmed) fail(tr(STR_ASK_MINI_SAVE_FAILED));
    return;
  }

  if (mode == Mode::LastAnswer) {
    if (!AskMini::loadAnswer(label, answer)) {
      fail(tr(STR_ASK_MINI_NO_ANSWER));
      return;
    }
    state = State::Answer;
    layout();
    requestUpdate();
    return;
  }

  LOG_INF("ASK", "network entry free=%u maxAlloc=%u", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  AskMini::Config config;
  if (!AskMini::loadConfig(config)) {
    fail(tr(STR_ASK_MINI_NOT_SET_UP));
    return;
  }
  if (!AskMini::loadRequest(request, label)) {
    fail(tr(STR_ASK_MINI_SAVE_FAILED));
    return;
  }
  sdFontSystem.releaseForNetwork(renderer);
  connect();
}

void AskMiniActivity::connect() {
  wifiActivated = true;
  if (hasActiveStationWifiConnection()) {
    ask();
    return;
  }
  state = State::Connecting;
  requestUpdate();
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput, true, true);
  if (!wifi) {
    fail(tr(STR_MEMORY_ERROR));
    return;
  }
  startActivityForResult(std::move(wifi), [this](const ActivityResult& result) {
    if (result.isCancelled || !hasActiveStationWifiConnection()) {
      leave();
      return;
    }
    ask();
  });
}

void AskMiniActivity::ask() {
  {
    RenderLock lock(*this);
    state = State::Asking;
  }
  requestUpdateAndWait();
  WiFi.setSleep(false);

  AskMini::Config config;
  if (!AskMini::loadConfig(config)) {
    fail(tr(STR_ASK_MINI_NOT_SET_UP));
    return;
  }
  if (ESP.getFreeHeap() < KOReaderSyncClient::MIN_FREE_HEAP_FOR_TLS ||
      ESP.getMaxAllocHeap() < KOReaderSyncClient::MIN_MAX_ALLOC_HEAP_FOR_TLS) {
    LOG_ERR("ASK", "Not enough heap for TLS (free=%u maxAlloc=%u)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    fail(tr(STR_MEMORY_ERROR));
    return;
  }

  const unsigned long started = millis();
  int status = -1;
  std::string body;
  {
    auto http = makeUniqueNoThrow<freeink::SecureHttpClient>();
    if (!http) {
      fail(tr(STR_MEMORY_ERROR));
      return;
    }
    // The wolfSSL transport has no CA bundle yet (see SecureHttpClient.h), like every other HTTPS client here.
    http->setInsecure();
    http->setTimeout(REQUEST_TIMEOUT_MS);
    if (http->begin(config.url)) {
      http->addHeader("Content-Type", "application/json");
      http->addHeader("Accept", "application/json");
      http->addHeader(config.header, config.token);
      status = http->POST(request);
      body = http->getString();
    } else {
      LOG_ERR("ASK", "Bad brain URL in %s", AskMini::CONFIG_PATH);
    }
    http->end();
  }
  LOG_INF("ASK", "POST %u bytes -> HTTP %d, %u bytes in %lu ms (free=%u)", static_cast<unsigned>(request.size()),
          status, static_cast<unsigned>(body.size()), millis() - started, ESP.getFreeHeap());

  if (status <= 0) {
    fail(tr(STR_ASK_MINI_NETWORK_ERROR));
    return;
  }
  const minimux::Answer reply = minimux::parseAnswer(body, status);
  if (!reply.ok) {
    LOG_ERR("ASK", "Brain error %d: %s", status, reply.text.c_str());
    fail(reply.text);
    return;
  }
  answer = reply.text;
  if (!AskMini::saveAnswer(label, answer)) LOG_ERR("ASK", "Could not keep the answer on SD");
  {
    RenderLock lock(*this);
    state = State::Answer;
    page = 0;
    layout();
  }
  requestUpdate(true);
}

void AskMiniActivity::fail(std::string message) {
  {
    RenderLock lock(*this);
    state = State::Failed;
    answer = std::move(message);
    page = 0;
    layout();
  }
  requestUpdate(true);
}

void AskMiniActivity::layout() {
  layoutWidth = renderer.getScreenWidth();
  layoutHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, !mappedInput.hasTouch(), false);
  const int width = std::max(1, safe.width - 2 * metrics.contentSidePadding);
  const auto measure = [this](const std::string& s) { return renderer.getTextWidth(BODY_FONT, s.c_str()); };

  lines.clear();
  labelLineCount = 0;
  if (state == State::Answer && !label.empty()) {
    lines = minimux::wrapLines(label, width, measure);
    labelLineCount = lines.size();
    lines.emplace_back();
  }
  for (auto& line : minimux::wrapLines(answer, width, measure)) lines.push_back(std::move(line));

  const Rect header = mappedInput.hasTouch() ? TouchHeaderBackButton::headerRect(renderer, mappedInput)
                                             : UITheme::getHeaderRect(renderer, metrics.headerHeight, safe);
  const int top = header.y + header.height + metrics.verticalSpacing;
  const int lineHeight = renderer.getLineHeight(BODY_FONT);
  // One line is kept for the page indicator.
  const int bottom = safe.y + safe.height - metrics.verticalSpacing - renderer.getLineHeight(UI_10_FONT_ID);
  const size_t perPage = static_cast<size_t>(std::max(1, (bottom - top) / std::max(1, lineHeight)));
  pages = minimux::paginate(lines, perPage);
  if (pages.empty()) pages.emplace_back();
  page = std::min(page, static_cast<int>(pages.size()) - 1);
}

void AskMiniActivity::nextPage() {
  if (page + 1 >= static_cast<int>(pages.size())) return;
  ++page;
  requestUpdate();
}

void AskMiniActivity::previousPage() {
  if (page <= 0) return;
  --page;
  requestUpdate();
}

void AskMiniActivity::leave() {
  if (mode == Mode::Handoff) {
    activityManager.goHome();
    return;
  }
  finish();
}

void AskMiniActivity::onExit() {
  Activity::onExit();
  if (mode != Mode::Network || restartArmed) return;
  if (wifiActivated) wifiOff();
  // Network boot carries only this screen; go back to where the question was asked.
  if (origin == AskMini::FROM_READER && !APP_STATE.openEpubPath.empty()) {
    silentRestartToReader(true);
  } else {
    silentRestart();
  }
}

void AskMiniActivity::loop() {
  if (state == State::Starting || state == State::Connecting || state == State::Asking) return;

  if (renderer.getScreenWidth() != layoutWidth || renderer.getScreenHeight() != layoutHeight) {
    {
      RenderLock lock(*this);
      layout();
    }
    requestUpdate();
  }

  if (mappedInput.hasTouch() && TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    leave();
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.hasTouch() && mappedInput.wasScreenTapped(x, y)) {
    if (x < renderer.getScreenWidth() / 3) {
      previousPage();
    } else {
      nextPage();
    }
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Left) {
    nextPage();
  } else if (swipe == MappedInputManager::SwipeDir::Down || swipe == MappedInputManager::SwipeDir::Right) {
    previousPage();
  }
  buttonNavigator.onNextRelease([this] { nextPage(); });
  buttonNavigator.onPreviousRelease([this] { previousPage(); });
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) leave();
}

void AskMiniActivity::render(RenderLock&&) {
  if (mode == Mode::Handoff && state != State::Failed) return;  // the restart popup is already up
  renderer.clearScreen();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, !mappedInput.hasTouch(), false);
  const int x = safe.x + metrics.contentSidePadding;
  const int width = std::max(1, safe.width - 2 * metrics.contentSidePadding);
  const Rect header = mappedInput.hasTouch() ? TouchHeaderBackButton::headerRect(renderer, mappedInput)
                                             : UITheme::getHeaderRect(renderer, metrics.headerHeight, safe);
  if (mappedInput.hasTouch()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_ASK_MINI), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_ASK_MINI));
  }

  if (state == State::Starting || state == State::Connecting || state == State::Asking) {
    const char* text = state == State::Asking ? tr(STR_ASK_MINI_ASKING) : tr(STR_CONNECTING);
    renderer.drawCenteredText(UI_12_FONT_ID, safe.y + safe.height / 2, text, true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    return;
  }

  const int lineHeight = renderer.getLineHeight(BODY_FONT);
  int y = header.y + header.height + metrics.verticalSpacing;
  const size_t firstIndex = static_cast<size_t>(page) * pages[0].size();
  const auto& current = pages[page];
  for (size_t i = 0; i < current.size(); ++i) {
    const bool bold = firstIndex + i < labelLineCount;
    renderer.drawText(BODY_FONT, x, y, current[i].c_str(), true, bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
    y += lineHeight;
  }

  if (pages.size() > 1) {
    char indicator[32];
    snprintf(indicator, sizeof(indicator), tr(STR_SYNC_PAGE_TOTAL_FORMAT), page + 1, static_cast<int>(pages.size()));
    const int indicatorWidth = renderer.getTextWidth(UI_10_FONT_ID, indicator);
    const int footerY = safe.y + safe.height - metrics.verticalSpacing - renderer.getLineHeight(UI_10_FONT_ID);
    renderer.drawText(UI_10_FONT_ID, x + width - indicatorWidth, footerY, indicator);
  }
  if (!mappedInput.hasTouch()) {
    const auto hints =
        mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, hints.btn1, hints.btn2, hints.btn3, hints.btn4);
  }
  renderer.displayBuffer();
}
