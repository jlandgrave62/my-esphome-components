#include "dynamic_jpeg.h"
#include "esphome/core/log.h"
#include <TJpg_Decoder.h>

namespace esphome {
namespace dynamic_jpeg {

static const char *const TAG = "dynamic_jpeg";

// Initialize the static references required for C-style library pointers
display::DisplayBuffer *DynamicJpegReceiver::current_display = nullptr;
uint8_t DynamicJpegReceiver::network_read_buffer[512] = {0};
static WiFiClient *global_client = nullptr;

void DynamicJpegReceiver::setup() {
  ESP_LOGI(TAG, "Initializing Dynamic JPEG Component");
}

void DynamicJpegReceiver::dump_config() {
  ESP_LOGCONFIG(TAG, "Dynamic JPEG Receiver Active");
}

// 1. Data Input Callback: Pulls data out of the TCP buffer on-the-fly
size_t DynamicJpegReceiver::tjpg_input_callback(JDEC* jd, uint8_t* buff, size_t nbyte) {
  if (!global_client || !global_client->connected()) {
    return 0;
  }
  
  size_t read_bytes = 0;
  uint32_t start_time = millis();
  
  // Block safely until network bytes arrive or timeout occurs
  while (global_client->available() < (int)nbyte && (millis() - start_time < 3000)) {
    yield();
  }

  if (global_client->available() > 0) {
    read_bytes = global_client->read(buff ? buff : network_read_buffer, nbyte);
  }
  return read_bytes;
}

// 2. Data Output Callback: Draws the decompressed pixel chunk to the screen canvas
int DynamicJpegReceiver::tjpg_output_callback(JDEC* jd, void* bitmap, JRECT* rect) {
  if (!current_display) return 0;

  uint16_t *rgb565_bitmap = (uint16_t *)bitmap;
  int16_t x_start = rect->left;
  int16_t y_start = rect->top;
  int16_t width   = rect->right - rect->left + 1;
  int16_t height  = rect->bottom - rect->top + 1;

  int pixel_index = 0;
  for (int16_t y = 0; y < height; y++) {
    for (int16_t x = 0; x < width; x++) {
      uint16_t raw_color = rgb565_bitmap[pixel_index++];
      
      // Separate RGB565 bitmasks out cleanly
      uint8_t r = ((raw_color >> 11) & 0x1F) << 3;
      uint8_t g = ((raw_color >> 5) & 0x3F) << 2;
      uint8_t b = (raw_color & 0x1F) << 3;
      
      current_display->draw_pixel_at(x_start + x, y_start + y, Color(r, g, b));
    }
  }
  return 1; // Signal the engine to proceed to the next macroblock
}

// 3. Main Download and Execution Routine
void DynamicJpegReceiver::download_and_render(display::DisplayBuffer *disp, const std::string &url) {
  if (url.empty() || !disp) return;

  // Split out host and path boundaries from standard URL strings
  std::string clean_url = url;
  if (clean_url.find("http://") == 0) clean_url = clean_url.substr(7);
  
  size_t slash_pos = clean_url.find("/");
  if (slash_pos == std::string::npos) return;

  std::string host = clean_url.substr(0, slash_pos);
  std::string path = clean_url.substr(slash_pos);
  
  size_t colon_pos = host.find(":");
  std::string ip = (colon_pos != std::string::npos) ? host.substr(0, colon_pos) : host;
  uint16_t port = (colon_pos != std::string::npos) ? atoi(host.substr(colon_pos + 1).c_str()) : 80;

  WiFiClient client;
  global_client = &client;
  current_display = disp;

  ESP_LOGD(TAG, "Connecting to camera proxy at %s:%d", ip.c_str(), port);
  if (!client.connect(ip.c_str(), port)) {
    ESP_LOGE(TAG, "Connection failed to camera source server");
    return;
  }

  // Submit formal HTTP Request headers
  client.print(String("GET ") + path.c_str() + " HTTP/1.1\r\n" +
               "Host: " + ip.c_str() + "\r\n" +
               "Connection: close\r\n\r\n");

  // Read past the HTTP wrapper lines to find raw data start
  while (client.connected()) {
    String line = client.readStringUntil('\n');
    if (line == "\r") break; 
  }

  // Execute decompression engine parsing steps directly
  JDEC decoder;
  void *work_space = malloc(3100); // TJpgDec workspace footprint size
  
  if (!work_space) {
    ESP_LOGE(TAG, "Failed to allocate parsing heap space!");
    client.stop();
    return;
  }

  // Run the conversion pipeline
  JRESULT prepare_result = jd_prepare(&decoder, tjpg_input_callback, work_space, 3100, nullptr);
  if (prepare_result == JDR_OK) {
    jd_decomp(&decoder, tjpg_output_callback, 0);
    ESP_LOGI(TAG, "Render complete!");
  } else {
    ESP_LOGE(TAG, "JPEG initialization failed. Error code: %d", prepare_result);
  }

  free(work_space);
  client.stop();
  current_display = nullptr;
  global_client = nullptr;
}

} // namespace dynamic_jpeg
} // namespace esphome
