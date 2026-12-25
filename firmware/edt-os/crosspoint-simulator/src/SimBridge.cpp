#include "SimBridge.h"

#include <lwip/sockets.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

extern std::atomic<bool> quitRequested;

namespace sim_bridge {
namespace {

SimSocket link{};
std::mutex eventsMutex;
std::deque<Event> events;
std::mutex sendMutex;
std::atomic<int> battery{100};
std::atomic<bool> onCharger{true};
std::string toolToOpen;

void parseLine(const char *line) {
  Event event;
  if (line[0] == 'C') {
    event.kind = 'C';
    const int read = std::sscanf(line + 1, "%d %d %d %d", &event.x[0],
                                 &event.y[0], &event.x[1], &event.y[1]);
    event.points = read >= 4 ? 2 : read >= 2 ? 1 : 0;
  } else if (line[0] == 'P') {
    int down = 0;
    if (std::sscanf(line + 1, "%7s %d", event.key, &down) != 2)
      return;
    event.kind = 'P';
    event.down = down != 0;
  } else if (line[0] == 'S') {
    int percent = 100;
    int charger = 1;
    if (std::sscanf(line + 1, "%d %d", &percent, &charger) == 2) {
      battery.store(percent < 0 ? 0 : percent > 100 ? 100 : percent);
      onCharger.store(charger != 0);
    }
    return;
  } else if (line[0] == 'M' && line[1] == ' ') {
    std::printf("[SIM] mo cong cu %s\n", line + 2);
    const std::lock_guard<std::mutex> lock(eventsMutex);
    toolToOpen = line + 2;
    return;
  } else if (line[0] == 'Q') {
    quitRequested.store(true);
    return;
  } else {
    return;
  }
  const std::lock_guard<std::mutex> lock(eventsMutex);
  // A slow frame must not leave a trail of old finger positions to replay.
  if (event.kind == 'C' && !events.empty() && events.back().kind == 'C' &&
      event.points > 0 && events.back().points == event.points && events.size() > 1)
    events.back() = event;
  else
    events.push_back(event);
}

void readLines() {
  std::string pending;
  char chunk[512];
  for (;;) {
    const int got = static_cast<int>(::recv(link, chunk, sizeof(chunk), 0));
    if (got <= 0)
      break;
    pending.append(chunk, static_cast<size_t>(got));
    size_t end = 0;
    while ((end = pending.find('\n')) != std::string::npos) {
      parseLine(pending.substr(0, end).c_str());
      pending.erase(0, end + 1);
    }
  }
  // Without its host this process has no window and nobody to stop it.
  quitRequested.store(true);
}

bool connectToHost() {
  const char *value = std::getenv("CROSSPOINT_SIM_BRIDGE");
  const int port = value ? std::atoi(value) : 0;
  if (port <= 0 || port > 65535)
    return false;
  link = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(static_cast<uint16_t>(port));
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (::connect(link, reinterpret_cast<sockaddr *>(&address),
                sizeof(address)) != 0) {
    std::fprintf(stderr, "[SIM] bridge: %s\n", simSocketError());
    _exit(1);
  }
  simSocketNoInherit(link);
  std::thread(readLines).detach();
  return true;
}

void sendMessage(char type, const void *data, uint32_t size) {
  std::vector<char> message(5 + size);
  message[0] = type;
  for (int i = 0; i < 4; ++i)
    message[1 + i] = static_cast<char>(size >> (8 * i));
  std::memcpy(message.data() + 5, data, size);
  const std::lock_guard<std::mutex> lock(sendMutex);
  for (size_t sent = 0; sent < message.size();) {
    const int n = static_cast<int>(::send(link, message.data() + sent,
                                          static_cast<int>(message.size() - sent), 0));
    if (n <= 0)
      return;
    sent += static_cast<size_t>(n);
  }
}

} // namespace

bool active() {
  static const bool connected = connectToHost();
  return connected;
}

bool peek(Event &event) {
  const std::lock_guard<std::mutex> lock(eventsMutex);
  if (events.empty())
    return false;
  event = events.front();
  return true;
}

bool takeToolToOpen(std::string &path) {
  const std::lock_guard<std::mutex> lock(eventsMutex);
  if (toolToOpen.empty())
    return false;
  path.swap(toolToOpen);
  toolToOpen.clear();
  return true;
}

void drop() {
  const std::lock_guard<std::mutex> lock(eventsMutex);
  if (!events.empty())
    events.pop_front();
}

void sendFrame(const uint32_t *argb, int panelWidth, int panelHeight) {
  // The panel is mounted on its side: portrait (x, y) is panel (y, height-1-x).
  std::vector<uint8_t> gray(static_cast<size_t>(panelWidth) * panelHeight);
  size_t at = 0;
  for (int y = 0; y < panelWidth; ++y)
    for (int x = 0; x < panelHeight; ++x)
      gray[at++] = static_cast<uint8_t>(
          argb[static_cast<size_t>(panelHeight - 1 - x) * panelWidth + y] >> 8);
  sendMessage('K', gray.data(), static_cast<uint32_t>(gray.size()));
}

void sendAudio(const int16_t *samples, size_t count) {
  sendMessage('A', samples, static_cast<uint32_t>(count * sizeof(int16_t)));
}

void sendState(int brightness, int warmth, bool lit, bool asleep) {
  static int last = -1;
  const int now = brightness | warmth << 8 | (lit ? 1 << 16 : 0) | (asleep ? 1 << 17 : 0);
  if (now == last)
    return;
  last = now;
  char text[80];
  const int size = std::snprintf(text, sizeof(text), "{\"sang\":%d,\"am\":%d,\"den\":%d,\"ngu\":%d}",
                                 brightness, warmth, lit ? 1 : 0, asleep ? 1 : 0);
  sendMessage('T', text, static_cast<uint32_t>(size));
}

// Kịch bản thử đặt sẵn pin và cáp: KG_SIM_PIN="40,0" là 40 %, không cắm cáp.
static bool datSan() {
  if (const char* e = getenv("KG_SIM_PIN")) { int p = 100, c = 1; if (std::sscanf(e, "%d,%d", &p, &c) == 2) { battery.store(p); onCharger.store(c != 0); } }
  return true;
}
bool charging() { static const bool d = datSan(); (void)d; return onCharger.load(); }
int batteryPercent() { (void)charging(); return battery.load(); }

} // namespace sim_bridge
