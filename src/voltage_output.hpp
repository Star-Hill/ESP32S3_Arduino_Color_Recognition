#pragma once

#include <stdint.h>

// ============================================
// 用户可配置的宏定义
// ============================================

// PWM输出引脚
#define VOLTAGE_OUTPUT_PIN 4

// PWM配置
#define VOLTAGE_PWM_FREQ 1000      // PWM频率 1kHz
#define VOLTAGE_PWM_RESOLUTION 12  // 12位分辨率 (0-4095)
#define VOLTAGE_PWM_CHANNEL 0      // PWM通道

// 检测阈值 (center_x大于这个值才认为检测到)
#define DETECTION_THRESHOLD 20

// 颜色对应的电压 (单位: V)
#define VOLTAGE_RED         3.3f   // 红色
#define VOLTAGE_GREEN       3.2f   // 绿色
#define VOLTAGE_YELLOW      3.1f   // 黄色
#define VOLTAGE_YELLOW_GREEN 3.0f  // 黄色+绿色
#define VOLTAGE_NONE        0.0f   // 未检测到

// ============================================
// 函数接口
// ============================================

/**
 * @brief 初始化电压输出模块
 */
void voltage_output_init(void);

/**
 * @brief 根据颜色检测中心点更新输出电压
 * @param red_center_x 红色的center_x值
 * @param yellow_center_x 黄色的center_x值
 * @param green_center_x 绿色的center_x值
 */
void voltage_output_update_from_center(uint8_t red_center_x, uint8_t yellow_center_x, uint8_t green_center_x);

/**
 * @brief 获取当前输出电压
 * @return 当前电压 (V)
 */
float voltage_output_get_current(void);