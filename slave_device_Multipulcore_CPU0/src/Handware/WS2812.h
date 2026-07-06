/**
 * @file WS2812.h
 * @brief RA8P1 WS2812 彩带驱动 — SPI1 (MOSI=P708, RSPCK=P415, ~2.4MHz)
 *
 * 使用 R_SPI_B_* 底层 API, 中断方式发送, 查找表编码。
 *
 * 编码方案:
 *   SPI 2.4MHz → Tbit≈417ns
 *   每 WS2812 位用 3 SPI bits: "0"=100, "1"=110
 *   查找表 bitExpand[256][3]: 1 字节 → 3 字节 SPI 编码
 *   每 LED = 3 色 × 3 SPI 字节 = 9 SPI 字节
 *   帧末 50 字节全 0 提供 >50µs RESET 脉冲
 *
 * 动画效果 (4 种):
 *   RainWater  — 彩虹流水
 *   ColorScan  — 彩色扫描
 *   Chase      — 双向追逐
 *   RainBreath — 彩虹呼吸
 */
#ifndef WS2812_H_
#define WS2812_H_

#include "hw_instances.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- 用户配置 ---- */
#define WS2812_NUM_LEDS         15
#define WS2812_BRIGHTNESS       255

/* ---- SPI 编码常量 ---- */
#define WS2812_SPI_BYTES_PER_COLOR  3
#define WS2812_BYTES_PER_LED       (3 * WS2812_SPI_BYTES_PER_COLOR)  /* = 9 */
#define WS2812_RESET_BYTES          50
#define WS2812_SPI_BUF_SIZE        (WS2812_NUM_LEDS * WS2812_BYTES_PER_LED + WS2812_RESET_BYTES)

/* ---- LED 关闭 ---- */
#define WS2812_OFF              0x000000

/* ---- 常用颜色 (GRB 格式, 24-bit) ---- */
#define WS2812_COLOR_BLACK      0x000000
#define WS2812_COLOR_RED        0x00FF00
#define WS2812_COLOR_GREEN      0xFF0000
#define WS2812_COLOR_BLUE       0x0000FF
#define WS2812_COLOR_YELLOW     0xFFFF00
#define WS2812_COLOR_CYAN       0xFF00FF
#define WS2812_COLOR_MAGENTA    0x00FFFF
#define WS2812_COLOR_WHITE      0xFFFFFF

/* ================================================================
 *  API 函数声明
 * ================================================================ */

/** 初始化 WS2812: 打开 SPI1, 注册回调, 构建查找表, 上电全灭 */
fsp_err_t WS2812_Init(void);

/** 发送帧缓冲到彩带 (中断方式, 阻塞等待完成 + RESET 脉冲) */
void WS_Show(void);

/** 设置单个 LED (GRB 格式) */
void WS_SetPixelBuf(uint16_t idx, uint8_t g, uint8_t r, uint8_t b);

/** 设置全部 LED 为同一颜色 */
void WS_SetAll(uint8_t R, uint8_t G, uint8_t B);

/** 设置指定位置 LED, 其余全灭 */
void WS_SetPos(uint16_t idx, uint8_t R, uint8_t G, uint8_t B);

/** 清空全部 LED */
void WS_ClearAll(void);

/* ---- 动画效果 (每个函数运行一个完整动画周期) ---- */

/** 彩虹流水: 全彩 HSV 色轮在整个彩带上平滑流动 */
void Effect_RainWater(uint16_t sp_ms);

/** 彩色扫描: 指定宽度的色块扫描整条彩带 */
void Effect_ColorScan(uint16_t width, uint16_t sp_ms);

/** 双向追逐: 两个光点从两端向中间追逐 */
void Effect_Chase(uint16_t sp_ms);

/** 彩虹呼吸: 全带同色呼吸渐变 */
void Effect_RainBreath(void);

/** 主循环入口: 顺序运行 4 种动画效果 (每个效果完成后自动切换) */
void WS2812_RunEffect(void);

/* ---- 运动状态指示 ---- */

/** 小车运动标志 (Chassis_Task 设置) */
extern volatile bool g_car_moving;

/** 机械臂运动标志 (Arm_Task 设置) */
extern volatile bool g_arm_moving;

/** 状态驱动主循环入口: 根据运动状态自动切换灯带颜色 */
void WS2812_RunState(void);

#ifdef __cplusplus
}
#endif

#endif /* WS2812_H_ */
