#pragma once
#include <functional>
#include <memory>
#include <string>

#include "activities/Activity.h"
#include "components/OptionPopup.h"

class ConfirmationActivity : public Activity {
 private:
  // Input data
  std::string heading;
  std::string body;
  std::string cancelLabel;
  std::string confirmLabel;
  bool notice = false;

  OptionPopup confirmPopup;

 public:
  ConfirmationActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::string& heading,
                       const std::string& body, const std::string& cancelLabel = {},
                       const std::string& confirmLabel = {});
  // A message with a single OK button; its result is always cancelled.
  static std::unique_ptr<ConfirmationActivity> makeNotice(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                          const std::string& heading, const std::string& body);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&& lock) override;
};
