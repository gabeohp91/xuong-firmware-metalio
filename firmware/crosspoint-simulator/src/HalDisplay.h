#pragma once
#include <Arduino.h>
#include <BoardConfig.h>
#include <EInkDisplay.h>

// Same switches as the firmware's lib/hal/HalDisplay.h, which this header
// replaces: 16-level UI, UI scale and hi-res icons on the Metalio E-Ink 4 Plus.
#ifndef CROSSPOINT_GRAY_UI
#define CROSSPOINT_GRAY_UI FREEINK_DEVICE_METALIO_EINK4_PLUS
#endif
#ifndef CROSSPOINT_UI_SCALE
#define CROSSPOINT_UI_SCALE FREEINK_DEVICE_METALIO_EINK4_PLUS
#endif
#ifndef CROSSPOINT_HIRES_UI_ICONS
#define CROSSPOINT_HIRES_UI_ICONS CROSSPOINT_UI_SCALE
#endif
// Calibrates real glass; nothing to tune in the simulator.
#undef CROSSPOINT_GRAY16_TUNING
#define CROSSPOINT_GRAY16_TUNING 0

class HalDisplay {
public:
  using Controller = BoardConfig::DisplayController;

  enum class GrayscaleMode : uint8_t { Overlay, Absolute, Direct };
  enum class GrayscaleEncoding : uint8_t {
    Unsupported,
    OverlayMasks,
    AbsolutePlanes,
  };
  enum class GrayscaleBase : uint8_t { Separate, Combined };

  struct GrayscaleCapabilities {
    GrayscaleEncoding encoding = GrayscaleEncoding::Unsupported;
    GrayscaleBase base = GrayscaleBase::Separate;
    bool stripUploads = false;
    bool asyncBase = false;
    bool stagingWhileBusy = false;

    constexpr bool supported() const {
      return encoding != GrayscaleEncoding::Unsupported;
    }
  };

  Controller getController() const;
  GrayscaleCapabilities grayscaleCapabilities(
      GrayscaleMode mode = GrayscaleMode::Overlay) const;
  const char* controllerName() const;
  const char* panelName() const { return nullptr; }

  void setReaderRefresh(bool) {}
  // The SDL preview already composes all grayscale levels.
  void setOverlayFullTone(bool) {}
  bool displayRetainedGrayscaleOverlay(uint16_t, uint16_t, uint16_t, uint16_t,
                                       bool) { return false; }

  // Constructor with pin configuration
  HalDisplay();

  // Destructor
  ~HalDisplay();

  // Refresh modes
  enum RefreshMode {
    FULL_REFRESH, // Full refresh with complete waveform
    HALF_REFRESH, // Half refresh (1720ms) - balanced quality and speed
    FAST_REFRESH  // Fast refresh using custom LUT
  };

  // Initialize the display hardware and driver
  void begin();
  void begin(bool seamless);

  static constexpr float UI_SCALE =
      CROSSPOINT_UI_SCALE ? BoardConfig::DEFAULT_DEVICE.uiScale : 1.0f;

  // Display dimensions
  static constexpr uint16_t DISPLAY_WIDTH = EInkDisplay::DISPLAY_WIDTH;
  static constexpr uint16_t DISPLAY_HEIGHT = EInkDisplay::DISPLAY_HEIGHT;
  static constexpr uint16_t DISPLAY_WIDTH_BYTES = DISPLAY_WIDTH / 8;
  static constexpr uint32_t BUFFER_SIZE = DISPLAY_WIDTH_BYTES * DISPLAY_HEIGHT;

  // Frame buffer operations
  void clearScreen(uint8_t color = 0xFF) const;
  void drawImage(const uint8_t *imageData, uint16_t x, uint16_t y, uint16_t w,
                 uint16_t h, bool fromProgmem = false) const;
  void drawImageTransparent(const uint8_t *imageData, uint16_t x, uint16_t y,
                            uint16_t w, uint16_t h,
                            bool fromProgmem = false) const;

  // Persistent black/white polarity used by the X4 Pro frontlight panel.
  void setInverted(bool inverted);
  bool toggleInverted();
  bool isInverted() const;

  void displayBuffer(RefreshMode mode = RefreshMode::FAST_REFRESH,
                     bool turnOffScreen = false);
  void displayBufferAsync(RefreshMode mode = RefreshMode::FAST_REFRESH);
  void waitRefreshComplete();
  bool supportsAsyncRefresh() const;
  void displayWindow(int x, int y, int w, int h, bool turnOffScreen = false);
  void displayGrayBuffer(bool turnOffScreen, void (*idleWork)(void* ctx), void* ctx);
  void refreshDisplay(RefreshMode mode = RefreshMode::FAST_REFRESH,
                      bool turnOffScreen = false);
  void setBusyWaitSliceHook(bool (*)(int8_t, uint8_t)) {}

  // Power management
  void deepSleep();
  void controllerIdle() {}
  void refreshVcom() {}
  void imageGrayLevels(uint8_t levels[4]) const {
    levels[0] = 0;
    levels[1] = 85;
    levels[2] = 170;
    levels[3] = 255;
  }

  // Access to frame buffer
  uint8_t *getFrameBuffer() const;
  uint8_t *lendFrameBufferStorage(uint32_t *sizeOut);
  void returnFrameBufferStorage();

  // Runtime geometry passthrough
  uint16_t getDisplayWidth() const;
  uint16_t getDisplayHeight() const;
  uint16_t getDisplayWidthBytes() const;
  uint32_t getBufferSize() const;

  void displayGrayscaleBase(RefreshMode fallback = HALF_REFRESH,
                            bool turnOffScreen = false);
  bool displayGrayscaleBase(GrayscaleMode mode,
                            RefreshMode fallback = HALF_REFRESH,
                            bool turnOffScreen = false);
  void preconditionGrayscale();
  void preconditionGrayscale(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

  void copyGrayscaleBuffers(const uint8_t *lsbBuffer, const uint8_t *msbBuffer);
  void copyGrayscaleLsbBuffers(const uint8_t *lsbBuffer);
  void copyGrayscaleMsbBuffers(const uint8_t *msbBuffer);
  void cleanupGrayscaleBuffers(const uint8_t *bwBuffer);
  // The glass shows this frame; the next grayscale overlay builds on it.
  void setGlassFrame(const uint8_t *bwBuffer);

  // 16-level image: 4 bpp, 0 = white .. 15 = darkest, left pixel in the high
  // nibble, DISPLAY_WIDTH / 2 bytes per panel row.
  bool supportsGray16Image() const { return CROSSPOINT_GRAY_UI; }
  bool displayGray16Image(const uint8_t *levels, bool fast);
  bool displayGray16ImageAsync(const uint8_t *levels, bool fast) {
    return displayGray16Image(levels, fast);
  }
  bool setGray16Levels(const uint8_t (*)[3]) { return false; }
  bool getGray16Levels(uint8_t (*)[3]) const { return false; }

  void displayGrayBuffer(bool turnOffScreen = false);

  // The simulator intentionally advertises strip grayscale support so host
  // builds exercise the same low-memory path as the device firmware, and so
  // streamed plane data can feed the same grayscale preview compositor as the
  // legacy full-frame API.
  void writeGrayscalePlaneStrip(bool lsbPlane, const uint8_t *rows,
                                uint16_t yStart, uint16_t numRows);
  bool supportsStripGrayscale() const;
  bool supportsAsyncGrayscaleBase() const;
  bool combinesGrayscaleBase() const;

  // Simulator only: call from main thread to push rendered pixels to SDL.
  void presentIfNeeded();
  // Simulator only: returns true once a hard shutdown has been requested.
  bool shouldQuit() const;

private:
  EInkDisplay einkDisplay;
  bool inverted = false;
};

extern HalDisplay display;
