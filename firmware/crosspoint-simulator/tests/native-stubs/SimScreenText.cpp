// Input tests draw nothing, so no label can ever be found on screen.
#include "../../src/SimScreenText.h"

namespace sim_screen_text {
bool find(const char *, int &, int &) { return false; }
} // namespace sim_screen_text
