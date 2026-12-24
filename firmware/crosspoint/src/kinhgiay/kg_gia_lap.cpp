// Chỉ dùng cho simulator: cửa sổ của nó hỏi hướng màn từ biến `renderer`.
#ifdef SIMULATOR
#include <GfxRenderer.h>
#include <HalDisplay.h>
GfxRenderer renderer(display);
#endif
