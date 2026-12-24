#pragma once
// Lets another program on this machine host the simulator inside its own
// device frame (the "Xưởng firmware" app). CROSSPOINT_SIM_BRIDGE=<port> makes
// the simulator connect to 127.0.0.1:<port>; run it with SDL_VIDEODRIVER=dummy
// so that no window opens.
//
// Simulator -> host: one type byte, a little-endian uint32 length, the payload.
//   'K'  a frame: one gray byte per pixel, as the device is held (portrait)
//   'A'  sound for the speaker: 16 kHz stereo int16, already at the set volume
//   'T'  JSON state: {"sang":0-100,"am":0-100,"den":0|1,"ngu":0|1}
// Host -> simulator: text lines.
//   C [x y [x y]]   every finger on the glass now, in portrait panel pixels
//   P <key> 0|1     home, truoc, sau, ai, tang, giam, nguon
//   S <percent> <charging 0|1>
//   M <path>        open this tool (.lua on the card), reloading it if it is open
//   Q               quit
#include <cstddef>
#include <cstdint>
#include <string>

namespace sim_bridge {

struct Event {
  char kind = 0; // 'C' touch, 'P' key
  int points = 0;
  int x[2] = {0, 0};
  int y[2] = {0, 0};
  char key[8] = {};
  bool down = false;
};

bool active();
// The next event without removing it; false when there is none.
bool peek(Event &event);
void drop();
// The tool asked for with 'M', once.
bool takeToolToOpen(std::string &path);

void sendFrame(const uint32_t *argb, int panelWidth, int panelHeight);
void sendAudio(const int16_t *samples, size_t count);
void sendState(int brightness, int warmth, bool lit, bool asleep);

// 100 % and charging when no host is connected.
int batteryPercent();
bool charging();

} // namespace sim_bridge
