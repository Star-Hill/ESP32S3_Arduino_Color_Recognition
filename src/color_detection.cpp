#include "color_detection.hpp"
#include "esp_log.h"
#include "esp_camera.h"
#include "dl_image.hpp"
#include "fb_gfx.h"
#include "color_detector.hpp"


using namespace std;
using namespace dl;

static const char *TAG = "color_detection";

static QueueHandle_t xQueueFrameI = NULL;
static QueueHandle_t xQueueEvent = NULL;
static QueueHandle_t xQueueFrameO = NULL;
static QueueHandle_t xQueueResult = NULL;

static bool gReturnFB = true;
static int g_max_color_area = 0;
color_data_t color_data[3];

/* 颜色阈值 */
vector<color_info_t> std_color_info = {
    {{151, 15, 70, 255, 90, 255}, 64, "red"},
    {{23, 34, 70, 255, 90, 255}, 64, "yellow"},
    {{45, 75, 70, 255, 90, 255}, 64, "green"}
};

static uint8_t state_value;

/* 安全的绘制矩形框函数 */
static void safe_draw_rect(camera_fb_t *frame, int x, int y, int w, int h, uint16_t color)
{
    if (frame == NULL || frame->buf == NULL) return;
    
    // 边界检查和裁剪
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x >= frame->width || y >= frame->height) return;
    if (w <= 0 || h <= 0) return;
    if (x + w > frame->width) w = frame->width - x;
    if (y + h > frame->height) h = frame->height - y;
    
    uint16_t *buf = (uint16_t*)frame->buf;
    
    // 绘制3像素宽的边框
    for (int t = 0; t < 3; t++)
    {
        int x1 = x + t;
        int y1 = y + t;
        int x2 = x + w - 1 - t;
        int y2 = y + h - 1 - t;
        
        if (x1 >= frame->width || y1 >= frame->height) break;
        if (x2 < 0 || y2 < 0) break;
        
        // 上边框
        if (y1 >= 0 && y1 < frame->height)
        {
            for (int i = x1; i <= x2 && i < frame->width; i++)
            {
                buf[y1 * frame->width + i] = color;
            }
        }
        
        // 下边框
        if (y2 >= 0 && y2 < frame->height)
        {
            for (int i = x1; i <= x2 && i < frame->width; i++)
            {
                buf[y2 * frame->width + i] = color;
            }
        }
        
        // 左边框
        if (x1 >= 0 && x1 < frame->width)
        {
            for (int i = y1; i <= y2 && i < frame->height; i++)
            {
                buf[i * frame->width + x1] = color;
            }
        }
        
        // 右边框
        if (x2 >= 0 && x2 < frame->width)
        {
            for (int i = y1; i <= y2 && i < frame->height; i++)
            {
                buf[i * frame->width + x2] = color;
            }
        }
    }
}

/* 绘制颜色检测框 */
static void draw_color_boxes(camera_fb_t *frame, vector<vector<color_detect_result_t>> &results, uint16_t *box_colors)
{
    for (int i = 0; i < results.size() && i < COLOR_NUM; ++i)
    {
        if (results[i].size() > 0)
        {
            // 找到最大的色块
            int max_index = 0;
            int max_area = 0;
            for (int j = 0; j < results[i].size(); ++j)
            {
                if (results[i][j].area > max_area)
                {
                    max_area = results[i][j].area;
                    max_index = j;
                }
            }
            
            // 获取边界框坐标
            int x = (int)results[i][max_index].box[0];
            int y = (int)results[i][max_index].box[1];
            int w = (int)results[i][max_index].box[2] - x;
            int h = (int)results[i][max_index].box[3] - y;
            
            // 绘制矩形框
            safe_draw_rect(frame, x, y, w, h, box_colors[i]);
            
            // 打印调试信息
            const char* color_names[] = {"RED", "YELLOW", "GREEN"};
            ESP_LOGI(TAG, "Drew %s box at (%d,%d) size %dx%d", 
                     color_names[i], x, y, w, h);
        }
    }
}

/* 获取颜色检测的结果 */
static void get_color_detection_result(uint16_t *image_ptr, int image_height, int image_width, vector<color_detect_result_t> &results, uint16_t color)
{
  int g_max_color_column_index = 0;
  for (int i = 0; i < results.size(); ++i)
  {
    if (results[i].area > g_max_color_area)
    {
      g_max_color_area= results[i].area;
      g_max_color_column_index = i;
    }
    
    switch (color)
    {
      case COLOR_RED:
        color_data[0].center_x = (uint8_t)results[g_max_color_column_index].center[0];
        color_data[0].center_y = (uint8_t)results[g_max_color_column_index].center[1];
        color_data[0].width = (uint8_t)(results[g_max_color_column_index].box[2] - results[g_max_color_column_index].box[0]);
        color_data[0].length = (uint8_t)(results[g_max_color_column_index].box[3] - results[g_max_color_column_index].box[1]);
        break;

      case COLOR_YELLOW:
        color_data[1].center_x = (uint8_t)results[g_max_color_column_index].center[0];
        color_data[1].center_y = (uint8_t)results[g_max_color_column_index].center[1];
        color_data[1].width = (uint8_t)(results[g_max_color_column_index].box[2] - results[g_max_color_column_index].box[0]);
        color_data[1].length = (uint8_t)(results[g_max_color_column_index].box[3] - results[g_max_color_column_index].box[1]);
        break;

      case COLOR_GREEN:
        color_data[2].center_x = (uint8_t)results[g_max_color_column_index].center[0];
        color_data[2].center_y = (uint8_t)results[g_max_color_column_index].center[1];
        color_data[2].width = (uint8_t)(results[g_max_color_column_index].box[2] - results[g_max_color_column_index].box[0]);
        color_data[2].length = (uint8_t)(results[g_max_color_column_index].box[3] - results[g_max_color_column_index].box[1]);
        break;

      default:
        break;
    }    
  }
}

static void task_process_handler(void *arg)
{
  camera_fb_t *frame = NULL;
  ColorDetector detector;
  
  for (int i = 0; i < std_color_info.size(); ++i)
  {
    detector.register_color(std_color_info[i].color_thresh, std_color_info[i].area_thresh, std_color_info[i].name);
  }
  
  vector<uint16_t> draw_colors = {
    COLOR_RED,
    COLOR_YELLOW,
    COLOR_GREEN
  };
  
  /* 定义框的颜色 (RGB565格式) */
  uint16_t box_colors[3] = {
    0xF800,  // 红色框
    0xFFE0,  // 黄色框
    0x07E0   // 绿色框
  };
  
  int draw_colors_num = draw_colors.size();
  
  ESP_LOGI(TAG, "========================================");
  ESP_LOGI(TAG, "=== Color Detection Task Started! ===");
  ESP_LOGI(TAG, "========================================");
  
  while (true)
  {
    if (xQueueReceive(xQueueFrameI, &frame, portMAX_DELAY))
    {
      std::vector<std::vector<color_detect_result_t>> &results = detector.detect((uint16_t *)frame->buf, {(int)frame->height, (int)frame->width, 3});
      
      /* 清空未检测到的颜色数据 */
      for(int i = 0; i < COLOR_NUM; ++i)
      {
        if(results[i].size() == 0)
        {
          color_data[i].center_x = 0;
          color_data[i].center_y = 0;
          color_data[i].width = 0;
          color_data[i].length = 0;
        }
      }
      
      /* 获取检测到的颜色块信息 */
      for (int i = 0; i < results.size(); ++i)
      {
        get_color_detection_result((uint16_t *)frame->buf, (int)frame->height, (int)frame->width, results[i], draw_colors[i % draw_colors_num]);
      }
      
      /* 检查是否有检测结果 */
      bool has_detection = false;
      for (int i = 0; i < results.size() && i < COLOR_NUM; ++i)
      {
          if (results[i].size() > 0)
          {
              has_detection = true;
              break;
          }
      }
      
      /* 在图像上绘制颜色框 */
      if (has_detection && frame->buf != NULL)
      {
          draw_color_boxes(frame, results, box_colors);
      }
      
      vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    if (xQueueFrameO)
    {
      if (xQueueSend(xQueueFrameO, &frame, 0) != pdTRUE)
      {
        esp_camera_fb_return(frame);
      }
    }
    else if (gReturnFB)
    {
      esp_camera_fb_return(frame);
    }
    else
    {
      free(frame);
    }
    
    if (xQueueResult)
    {
      if (uxQueueSpacesAvailable(xQueueResult) == 0)
      {
        color_data_t dummy;
        xQueueReceive(xQueueResult, &dummy, 0);
      }
      xQueueSend(xQueueResult, &color_data, 0);
    }          
  }
}

static void task_event_handler(void *arg)
{
    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void register_color_detection(const QueueHandle_t frame_i,
                                   const QueueHandle_t event,
                                   const QueueHandle_t result,
                                   const QueueHandle_t frame_o,
                                   const bool camera_fb_return)
{
  xQueueFrameI = frame_i;
  xQueueFrameO = frame_o;
  xQueueEvent = event;
  xQueueResult = result;
  gReturnFB = camera_fb_return;

  xTaskCreatePinnedToCore(task_process_handler, TAG, 8 * 1024, NULL, 5, NULL, 1);
}