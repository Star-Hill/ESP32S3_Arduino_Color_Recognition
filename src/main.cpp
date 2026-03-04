#include "camera_setting.h"
#include "color_detection.hpp"
#include "iic_data_send.hpp"
#include "esp_camera.h"
#include <WiFi.h>

#define CAMERA_MODEL_ESP32S3_EYE // Has PSRAM

static QueueHandle_t xQueueAIFrame = NULL;
static QueueHandle_t xQueueIICData = NULL;

// ===========================
// 修改为你的WiFi信息
// ===========================
const char* ssid = "ai";              // 连接WiFi名称
const char* password = "12345678";    // 连接WiFi密码

void startCameraServer();

void setup() {
  Serial.begin(115200);
  Serial.println();
  
  /* 创建图像传输队列 */
  xQueueAIFrame = xQueueCreate(2, sizeof(camera_fb_t *)); 
  /* 创建IIC数据传输队列 */
  xQueueIICData = xQueueCreate(2, sizeof(color_data_t *) * SEND_CLOLOR_NUM);

  /* 注册摄像头处理任务 */
  register_camera(PIXFORMAT_RGB565, FRAMESIZE_QQVGA, 4, xQueueAIFrame);
  /* 注册颜色识别任务 */
  register_color_detection(xQueueAIFrame, NULL, xQueueIICData, NULL, true);
  /* 注册IIC数据传输任务 */
  register_iic_data_send(xQueueIICData, NULL);
  
  // ===========================
  // 连接到WiFi网络 (STA模式)
  // ===========================
  WiFi.mode(WIFI_STA);           // 设置为Station模式
  WiFi.setSleep(false);          // 禁用WiFi休眠以提高性能
  WiFi.begin(ssid, password);    // 开始连接WiFi
  
  Serial.print("WiFi connecting");
  
  // 等待WiFi连接成功
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("");
  Serial.println("WiFi connected");
  
  // 启动摄像头服务器
  startCameraServer();

  Serial.print("Camera Ready! Use 'http://");
  Serial.print(WiFi.localIP());  // 打印ESP32在局域网中的IP地址
  Serial.println("' to connect");
}

void loop() 
{
  delay(1000);
}