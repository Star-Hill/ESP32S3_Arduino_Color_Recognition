#include "iic_data_send.hpp"
#include "voltage_output.hpp"  // ← 新增!
#include "Wire.h"
#include <string.h>

#define I2C_SLAVE_ADDRESS 0x52

static QueueHandle_t xQueueResultI = NULL;
static QueueHandle_t xQueueResultO = NULL;

static const char *TAG = "iic_data_send";
static const int sdaPin = 5;
static const int sclPin = 6;
static const uint32_t i2cFrequency = 100000;

send_color_data_t send_color_data[3];
static send_color_data_t last_color_data[3];

static uint8_t rec = 0xFF;
static uint8_t send_data[4] = {0};

static void iic_receive(int len)
{
  while(Wire.available())
  {
    rec = Wire.read();
  }  
}

static void iic_request()
{
    /* 发送红色色块数据 */
    if(rec == 0x00) 
    {
        send_data[0] = send_color_data[0].center_x;
        send_data[1] = send_color_data[0].center_y;
        send_data[2] = send_color_data[0].width;
        send_data[3] = send_color_data[0].length;
    }
    /* 发送黄色色块数据 */
    else if(rec == 0x01)
    {
        send_data[0] = send_color_data[1].center_x;
        send_data[1] = send_color_data[1].center_y;
        send_data[2] = send_color_data[1].width;
        send_data[3] = send_color_data[1].length;
    }
    /* 发送绿色色块数据 */
    else if(rec == 0x02)
    {
        send_data[0] = send_color_data[2].center_x;
        send_data[1] = send_color_data[2].center_y;
        send_data[2] = send_color_data[2].width;
        send_data[3] = send_color_data[2].length;
    }
    /* 发送ID数据 */
    else if(rec == 0x03)
    {
        send_data[0] = send_color_data[0].id;
        send_data[1] = send_color_data[1].id;
        send_data[2] = send_color_data[2].id;
        send_data[3] = 0;
    }
    
    Wire.slaveWrite(send_data, sizeof(send_data));
}

/* 检测数据是否发生变化 */
static bool is_data_changed()
{
    for (int i = 0; i < 3; i++)
    {
        if (send_color_data[i].center_x != last_color_data[i].center_x)
        {
            return true;
        }
    }
    return false;
}

/* 保存当前数据为历史数据 */
static void save_current_data()
{
    memcpy(last_color_data, send_color_data, sizeof(last_color_data));
}

/* 打印颜色数据 */
static void print_color_data()
{
    printf("center_x: red:%d yellow:%d green:%d\r\n", 
           send_color_data[0].center_x, 
           send_color_data[1].center_x, 
           send_color_data[2].center_x);
}

static void task_process_handler(void *arg)
{
  /* IIC初始化 */
  Wire.begin((uint8_t)I2C_SLAVE_ADDRESS, sdaPin, sclPin, i2cFrequency);
  Wire.onReceive(iic_receive);
  Wire.onRequest(iic_request);

  /* ← 新增: 初始化电压输出模块 */
  voltage_output_init();

  /* 初始化历史数据 */
  memset(last_color_data, 0, sizeof(last_color_data));

  TickType_t last_print_time = xTaskGetTickCount();
  const TickType_t print_interval = pdMS_TO_TICKS(1000);

  while (true)
  {
    /* 接收最新数据 */
    if (xQueueReceive(xQueueResultI, &send_color_data, pdMS_TO_TICKS(10)))
    {
        /* ★★★ 新增: 更新电压输出 ★★★ */
        voltage_output_update_from_center(
            send_color_data[0].center_x,  // 红色
            send_color_data[1].center_x,  // 黄色
            send_color_data[2].center_x   // 绿色
        );
        
        /* 检测到数据变化,立即打印 */
        if (is_data_changed())
        {
            print_color_data();
            save_current_data();
            last_print_time = xTaskGetTickCount();
        }
        /* 数据未变化,但超过1秒,也打印一次 */
        else if ((xTaskGetTickCount() - last_print_time) >= print_interval)
        {
            print_color_data();
            last_print_time = xTaskGetTickCount();
        }
    }
    /* 没有新数据,但超过1秒,打印当前数据 */
    else if ((xTaskGetTickCount() - last_print_time) >= print_interval)
    {
        print_color_data();
        last_print_time = xTaskGetTickCount();
    }
  }
}

void register_iic_data_send(const QueueHandle_t result_i,
                            const QueueHandle_t result_o)
{
  xQueueResultI = result_i;
  xQueueResultO = result_o;

  xTaskCreatePinnedToCore(task_process_handler, TAG, 5 * 1024, NULL, 5, NULL, 1);
}