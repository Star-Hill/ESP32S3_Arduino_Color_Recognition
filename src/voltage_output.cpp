#include "voltage_output.hpp"
#include <Arduino.h>

static const char *TAG = "voltage_output";

// 当前状态
static float current_voltage = 0.0f;

// ESP32的最大输出电压 (3.3V)
#define MAX_VOLTAGE 3.3f

/**
 * @brief 电压转PWM占空比
 * @param voltage 目标电压 (V)
 * @return PWM占空比值 (0-4095)
 */
static uint32_t voltage_to_pwm(float voltage)
{
    if (voltage < 0.0f) voltage = 0.0f;
    if (voltage > MAX_VOLTAGE) voltage = MAX_VOLTAGE;
    
    // 计算占空比: (voltage / 3.3V) * 4095
    uint32_t duty = (uint32_t)((voltage / MAX_VOLTAGE) * ((1 << VOLTAGE_PWM_RESOLUTION) - 1));
    
    return duty;
}

/**
 * @brief 设置输出电压
 */
static void voltage_output_set(float voltage)
{
    uint32_t duty = voltage_to_pwm(voltage);
    ledcWrite(VOLTAGE_PWM_CHANNEL, duty);
    current_voltage = voltage;
    
    Serial.printf("[%s] Output: %.2fV (PWM duty: %lu/%lu)\n", 
                  TAG, voltage, duty, (1 << VOLTAGE_PWM_RESOLUTION) - 1);
}

/**
 * @brief 初始化电压输出模块
 */
void voltage_output_init(void)
{
    Serial.printf("[%s] Initializing voltage output on GPIO%d\n", TAG, VOLTAGE_OUTPUT_PIN);
    
    // 配置PWM
    ledcSetup(VOLTAGE_PWM_CHANNEL, VOLTAGE_PWM_FREQ, VOLTAGE_PWM_RESOLUTION);
    
    // 绑定引脚
    ledcAttachPin(VOLTAGE_OUTPUT_PIN, VOLTAGE_PWM_CHANNEL);
    
    // 初始输出0V
    ledcWrite(VOLTAGE_PWM_CHANNEL, 0);
    
    current_voltage = 0.0f;
    
    Serial.printf("[%s] Voltage output initialized:\n", TAG);
    Serial.printf("[%s]   Pin: GPIO%d\n", TAG, VOLTAGE_OUTPUT_PIN);
    Serial.printf("[%s]   Frequency: %d Hz\n", TAG, VOLTAGE_PWM_FREQ);
    Serial.printf("[%s]   Resolution: %d bits\n", TAG, VOLTAGE_PWM_RESOLUTION);
    Serial.printf("[%s]   Detection threshold: %d\n", TAG, DETECTION_THRESHOLD);
    Serial.printf("[%s]   RED -> %.1fV\n", TAG, VOLTAGE_RED);
    Serial.printf("[%s]   GREEN -> %.1fV\n", TAG, VOLTAGE_GREEN);
    Serial.printf("[%s]   YELLOW -> %.1fV\n", TAG, VOLTAGE_YELLOW);
    Serial.printf("[%s]   YELLOW+GREEN -> %.1fV\n", TAG, VOLTAGE_YELLOW_GREEN);
}

/**
 * @brief 根据颜色检测中心点更新输出电压
 */
void voltage_output_update_from_center(uint8_t red_center_x, uint8_t yellow_center_x, uint8_t green_center_x)
{
    // 判断是否检测到各个颜色 (center_x > 阈值)
    bool red_detected = (red_center_x > DETECTION_THRESHOLD);
    bool yellow_detected = (yellow_center_x > DETECTION_THRESHOLD);
    bool green_detected = (green_center_x > DETECTION_THRESHOLD);
    
    // 记录当前电压,用于判断是否需要更新
    static float last_voltage = -1.0f;
    float target_voltage;
    
    // 判断颜色组合,设置对应电压
    if (!red_detected && !yellow_detected && !green_detected)
    {
        // 未检测到任何颜色
        target_voltage = VOLTAGE_NONE;
    }
    else if (red_detected && !yellow_detected && !green_detected)
    {
        // 只有红色
        target_voltage = VOLTAGE_RED;
    }
    else if (!red_detected && !yellow_detected && green_detected)
    {
        // 只有绿色
        target_voltage = VOLTAGE_GREEN;
    }
    else if (!red_detected && yellow_detected && !green_detected)
    {
        // 只有黄色
        target_voltage = VOLTAGE_YELLOW;
    }
    else if (!red_detected && yellow_detected && green_detected)
    {
        // 黄色+绿色
        target_voltage = VOLTAGE_YELLOW_GREEN;
    }
    else if (red_detected && yellow_detected && !green_detected)
    {
        // 红色+黄色 - 优先红色
        target_voltage = VOLTAGE_RED;
    }
    else if (red_detected && !yellow_detected && green_detected)
    {
        // 红色+绿色 - 优先红色
        target_voltage = VOLTAGE_RED;
    }
    else
    {
        // 三种颜色都有 - 优先红色
        target_voltage = VOLTAGE_RED;
    }
    
    // 只有电压改变时才更新和打印
    if (target_voltage != last_voltage)
    {
        last_voltage = target_voltage;
        voltage_output_set(target_voltage);
        
        // 打印检测状态
        Serial.printf("[%s] Colors: R=%d Y=%d G=%d -> %.2fV\n", 
                      TAG, red_center_x, yellow_center_x, green_center_x, target_voltage);
    }
}

/**
 * @brief 获取当前输出电压
 */
float voltage_output_get_current(void)
{
    return current_voltage;
}