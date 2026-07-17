#pragma once
#include "esphome/core/component.h"
#include "esphome/components/display/display_buffer.h"
#include <WiFiClient.h>
#include <vector>

namespace esphome {
namespace dynamic_jpeg {

class DynamicJpegReceiver : public Component {
 public:
  void setup() override;
  void dump_config() override;
  
  // Downloads image from a local URL and directly renders it to the screen buffer
  void download_and_render(display::DisplayBuffer *disp, const std::string &url);

  // Accessible pointers for the global C static callback wrapper
  static display::DisplayBuffer *current_display;

 private:
  static uint8_t network_read_buffer[512];
  static size_t tjpg_input_callback(JDEC* jd, uint8_t* buff, size_t nbyte);
  static int tjpg_output_callback(JDEC* jd, void* bitmap, JRECT* rect);
};

} // namespace dynamic_jpeg
} // namespace esphome
