#include "camera_setting.h"
#include "color_detection.hpp"
#include "iic_data_send.hpp"
#include "esp_camera.h"
#include "esp_log.h"
#include <WiFi.h>

#define CAMERA_MODEL_ESP32S3_EYE

static QueueHandle_t xQueueAIFrame = NULL;
static QueueHandle_t xQueueIICData = NULL;
static QueueHandle_t xQueueStreamFrame = NULL;  // ← 新增! 用于视频流

const char* ssid = "ai";
const char* password = "12345678";

void startCameraServer();

// ← 新增! 提供给app_httpd.cpp使用的函数
extern "C" QueueHandle_t get_stream_frame_queue()
{
  ESP_LOGI("main", "get_stream_frame_queue() called, returning %p", xQueueStreamFrame);
  return xQueueStreamFrame;
}

void setup() {
  Serial.begin(115200);
  Serial.println();
  
  ESP_LOGI("main", "========================================");
  ESP_LOGI("main", "=== ESP32S3 Color Detection System ===");
  ESP_LOGI("main", "========================================");
  
  /* 创建图像传输队列 */
  xQueueAIFrame = xQueueCreate(2, sizeof(camera_fb_t *)); 
  /* 创建IIC数据传输队列 */
  xQueueIICData = xQueueCreate(2, sizeof(color_data_t) * 3);  // 注意:不是指针!
  /* ← 新增! 创建视频流队列 */
  xQueueStreamFrame = xQueueCreate(2, sizeof(camera_fb_t *));
  
  ESP_LOGI("main", "Queue AIFrame: %p", xQueueAIFrame);
  ESP_LOGI("main", "Queue IICData: %p", xQueueIICData);
  ESP_LOGI("main", "Queue StreamFrame: %p", xQueueStreamFrame);  // ← 新增!

  /* 注册摄像头处理任务 */
  ESP_LOGI("main", "Registering camera...");
  register_camera(PIXFORMAT_RGB565, FRAMESIZE_QQVGA, 2, xQueueAIFrame);
  
  /* ← 关键修改! 注册颜色识别任务 */
  ESP_LOGI("main", "Registering color detection...");
  register_color_detection(xQueueAIFrame, NULL, xQueueIICData, xQueueStreamFrame, false);
  //                                                            ↑              ↑
  //                                                   xQueueStreamFrame    false!
  
  /* 注册IIC数据传输任务 */
  ESP_LOGI("main", "Registering IIC...");
  register_iic_data_send(xQueueIICData, NULL);
  
  // WiFi配置
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(ssid, password);
  
  Serial.print("WiFi connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("");
  Serial.println("WiFi connected");
  
  ESP_LOGI("main", "Starting camera server...");
  startCameraServer();

  Serial.print("Camera Ready! Use 'http://");
  Serial.print(WiFi.localIP());
  Serial.println("' to connect");
  
  ESP_LOGI("main", "========================================");
  ESP_LOGI("main", "=== Setup Complete ===");
  ESP_LOGI("main", "========================================");
}

void loop() 
{
  delay(1000);
}