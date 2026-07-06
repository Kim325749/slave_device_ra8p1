/**
 * @file WS2812.c
 * @brief RA8P1 WS2812 彩带驱动 — SPI1 (MOSI=P708, RSPCK=P415, ~2.4MHz)
 *
 * 使用 R_SPI_B_* 底层 API, 中断方式发送, 查找表编码。
 *
 * FreeRTOS 移植:
 *   - 毫秒级延时使用 vTaskDelay (让出 CPU)
 *   - 微秒级延时保留 R_BSP_SoftwareDelay (硬件时序)
 *   - SPI 控制块: g_spi1.p_ctrl, 配置: g_spi1_cfg
 */

#include "WS2812.h"
#include "hw_instances.h"
#include "r_spi_b.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "common_data.h"
#include "ipc/ipc_manager.h"
#include <string.h>

/* ============================================================
 *  SPI 实例别名 (匹配用户配置)
 * ============================================================ */
#define WS_SPI_CTRL     (g_spi1.p_ctrl)
#define WS_SPI_CFG      g_spi1_cfg
#define SPI_BIT_WIDTH   SPI_BIT_WIDTH_8_BITS

/* ============================================================
 *  静态变量
 * ============================================================ */

/** 查找表: bitExpand[val][0..2] = 3 字节 SPI 编码 */
static uint8_t bitExpand[256][3];

/** 帧缓冲: LED_COUNT × 9 字节编码 + 50 复位字节 */
static uint8_t dmaBuffer[WS2812_SPI_BUF_SIZE];

/** SPI 传输完成标志 (ISR 置位) */
static volatile bool g_spi_tx_done = false;

/** SPI 已初始化标志 */
static bool g_ws2812_ready = false;

/** 效果索引 (用于 WS2812_RunEffect 循环) */
static uint8_t g_effect_idx = 0;

/* ---- 运动状态标志 (Chassis_Task / Arm_Task 写入) ---- */
volatile bool g_car_moving = false;
volatile bool g_arm_moving = false;

/** 当前灯带显示模式: false=自动状态驱动, true=手动颜色覆盖 */
static bool g_manual_override = false;
static uint8_t g_manual_r = 255, g_manual_g = 255, g_manual_b = 255;

/* ============================================================
 *  内部函数声明
 * ============================================================ */

static void BuildLookupTable(void);
static void WS_ClearResetBytes(void);
static void HueToRGB(uint8_t hue, uint8_t *r, uint8_t *g, uint8_t *b);
static void ScaleColor(uint8_t *r, uint8_t *g, uint8_t *b);

/* ============================================================
 *  SPI 回调 — ISR 中置位传输完成标志
 * ============================================================ */
void spi_callback(spi_callback_args_t *p_args)
{
    if (SPI_EVENT_TRANSFER_COMPLETE == p_args->event)
    {
        g_spi_tx_done = true;
    }
}

/* ============================================================
 *  BuildLookupTable — 构建 256×3 查找表
 * ============================================================ */
static void BuildLookupTable(void)
{
    for (uint16_t i = 0; i < 256; i++)
    {
        uint8_t b = (uint8_t)i;
        uint8_t *p = bitExpand[i];
        uint32_t spiBits = 0;
        for (int8_t bit = 7; bit >= 0; bit--)
        {
            if (b & (1 << bit))
                spiBits = (spiBits << 3) | 0x06;  /* 1 码: 110 */
            else
                spiBits = (spiBits << 3) | 0x04;  /* 0 码: 100 */
        }
        p[0] = (uint8_t)((spiBits >> 16) & 0xFF);
        p[1] = (uint8_t)((spiBits >> 8)  & 0xFF);
        p[2] = (uint8_t)(spiBits & 0xFF);
    }
}

/* ============================================================
 *  WS_ClearResetBytes — 帧末 50 字节全 0 (RESET > 50µs)
 * ============================================================ */
static void WS_ClearResetBytes(void)
{
    uint16_t data_end = WS2812_NUM_LEDS * WS2812_BYTES_PER_LED;
    for (uint16_t i = data_end; i < WS2812_SPI_BUF_SIZE; i++)
    {
        dmaBuffer[i] = 0x00;
    }
}

/* ============================================================
 *  WS_SetPixelBuf — 设置单个 LED (GRB 顺序)
 * ============================================================ */
void WS_SetPixelBuf(uint16_t idx, uint8_t g, uint8_t r, uint8_t b)
{
    if (idx >= WS2812_NUM_LEDS) return;
    uint8_t *dst = &dmaBuffer[idx * WS2812_BYTES_PER_LED];
    uint8_t *pg = bitExpand[g];
    uint8_t *pr = bitExpand[r];
    uint8_t *pb = bitExpand[b];

    /* G */
    dst[0] = pg[0]; dst[1] = pg[1]; dst[2] = pg[2];
    /* R */
    dst[3] = pr[0]; dst[4] = pr[1]; dst[5] = pr[2];
    /* B */
    dst[6] = pb[0]; dst[7] = pb[1]; dst[8] = pb[2];
}

/* ============================================================
 *  WS_Show — 中断方式发送帧缓冲 + 等待完成 + RESET 脉冲
 * ============================================================ */
void WS_Show(void)
{
    g_spi_tx_done = false;
    R_SPI_B_Write(WS_SPI_CTRL, dmaBuffer, WS2812_SPI_BUF_SIZE, SPI_BIT_WIDTH);
    while (!g_spi_tx_done)
    {
        /* 等待 SPI 传输完成 (ISR 置位 g_spi_tx_done) */
    }
    /* 保证复位时间 > 50µs (硬件时序, 保留微秒延时) */
    R_BSP_SoftwareDelay(100, BSP_DELAY_UNITS_MICROSECONDS);
}

/* ============================================================
 *  WS_SetAll — 全部 LED 设为同一颜色
 * ============================================================ */
void WS_SetAll(uint8_t R, uint8_t G, uint8_t B)
{
    for (uint16_t i = 0; i < WS2812_NUM_LEDS; i++)
    {
        WS_SetPixelBuf(i, G, R, B);
    }
    WS_Show();
}

/* ============================================================
 *  WS_SetPos — 指定位置 LED 亮, 其余灭
 * ============================================================ */
void WS_SetPos(uint16_t idx, uint8_t R, uint8_t G, uint8_t B)
{
    for (uint16_t i = 0; i < WS2812_NUM_LEDS; i++)
    {
        if (i == idx)
            WS_SetPixelBuf(i, G, R, B);
        else
            WS_SetPixelBuf(i, 0, 0, 0);
    }
    WS_Show();
}

/* ============================================================
 *  WS_ClearAll — 全部 LED 灭
 * ============================================================ */
void WS_ClearAll(void)
{
    WS_SetAll(0, 0, 0);
}

/* ============================================================
 *  HueToRGB — HSV 色相 → RGB (饱和度/亮度固定 100%)
 * ============================================================ */
static void HueToRGB(uint8_t hue, uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint8_t seg = hue / 43;
    uint8_t rem = (hue % 43) * 6;
    switch (seg)
    {
        case 0: *r = 255;       *g = rem;        *b = 0;         break;
        case 1: *r = (uint8_t)(255 - rem); *g = 255; *b = 0;    break;
        case 2: *r = 0;         *g = 255;        *b = rem;       break;
        case 3: *r = 0;         *g = (uint8_t)(255 - rem); *b = 255; break;
        case 4: *r = rem;       *g = 0;          *b = 255;       break;
        case 5: *r = 255;       *g = 0;          *b = (uint8_t)(255 - rem); break;
        default:*r = 255;       *g = 0;          *b = 255;       break;
    }
}

/* ============================================================
 *  ScaleColor — 按全局亮度缩放颜色分量
 * ============================================================ */
static void ScaleColor(uint8_t *r, uint8_t *g, uint8_t *b)
{
    *r = (uint8_t)(((uint16_t)*r * WS2812_BRIGHTNESS) >> 8);
    *g = (uint8_t)(((uint16_t)*g * WS2812_BRIGHTNESS) >> 8);
    *b = (uint8_t)(((uint16_t)*b * WS2812_BRIGHTNESS) >> 8);
}

/* ============================================================
 *  Effect_RainWater — 彩虹流水
 *  全彩 HSV 色轮在整个彩带上平滑流动
 * ============================================================ */
void Effect_RainWater(uint16_t sp_ms)
{
    for (uint16_t pos = 0; pos < 256; pos += 4)
    {
        for (uint16_t i = 0; i < WS2812_NUM_LEDS; i++)
        {
            uint8_t h = (uint8_t)((pos + i * 18) & 0xFF);
            uint8_t r, g, b;
            HueToRGB(h, &r, &g, &b);
            ScaleColor(&r, &g, &b);
            WS_SetPixelBuf(i, g, r, b);
        }
        WS_Show();
        vTaskDelay(pdMS_TO_TICKS(sp_ms));
    }
}

/* ============================================================
 *  Effect_ColorScan — 彩色扫描
 *  指定宽度的色块扫描整条彩带
 * ============================================================ */
void Effect_ColorScan(uint16_t width, uint16_t sp_ms)
{
    uint8_t h = 0;
    for (int16_t i = (int16_t)(-(int16_t)width); i < (int16_t)WS2812_NUM_LEDS + (int16_t)width; i++)
    {
        for (uint16_t j = 0; j < WS2812_NUM_LEDS; j++)
        {
            if (j >= (uint16_t)i && j < (uint16_t)(i + (int16_t)width))
            {
                uint8_t r, g, b;
                HueToRGB(h, &r, &g, &b);
                ScaleColor(&r, &g, &b);
                WS_SetPixelBuf(j, g, r, b);
            }
            else
            {
                WS_SetPixelBuf(j, 0, 0, 0);
            }
        }
        WS_Show();
        h = (uint8_t)(h + 20);
        vTaskDelay(pdMS_TO_TICKS(sp_ms));
    }
}

/* ============================================================
 *  Effect_Chase — 双向追逐
 *  两个光点从两端向中间追逐
 * ============================================================ */
void Effect_Chase(uint16_t sp_ms)
{
    for (uint16_t f = 0, b = WS2812_NUM_LEDS - 1; f <= b; f++, b--)
    {
        for (uint16_t i = 0; i < WS2812_NUM_LEDS; i++)
        {
            if (i == f)
                WS_SetPixelBuf(i, 80, 255, 0);       /* 绿 */
            else if (i == b)
                WS_SetPixelBuf(i, 0, 255, 200);      /* 青蓝 */
            else
                WS_SetPixelBuf(i, 0, 0, 0);          /* 灭 */
        }
        WS_Show();
        vTaskDelay(pdMS_TO_TICKS(sp_ms));
    }
}

/* ============================================================
 *  Effect_RainBreath — 彩虹呼吸
 *  全带同色呼吸渐变 (色相旋转 + 亮度呼吸)
 * ============================================================ */
void Effect_RainBreath(void)
{
    for (uint16_t h = 0; h < 255; h += 2)
    {
        uint8_t r, g, b;
        HueToRGB((uint8_t)h, &r, &g, &b);
        ScaleColor(&r, &g, &b);
        for (uint16_t i = 0; i < WS2812_NUM_LEDS; i++)
        {
            WS_SetPixelBuf(i, g, r, b);
        }
        WS_Show();
        vTaskDelay(pdMS_TO_TICKS(12));
    }
}

/* ============================================================
 *  WS2812_Init — 初始化 WS2812 (FreeRTOS 版本)
 *
 *  在 Init_Task 中调用一次, scheduler 已运行。
 * ============================================================ */
fsp_err_t WS2812_Init(void)
{
    if (g_ws2812_ready) return FSP_SUCCESS;

    fsp_err_t err;

    /* 1. 打开 SPI1 (使用底层 R_SPI_B_Open API) */
    err = R_SPI_B_Open(WS_SPI_CTRL, &WS_SPI_CFG);
    if (FSP_SUCCESS != err) return err;

    /* 2. 注册回调 */
    static spi_callback_args_t spi_cb_mem;
    err = R_SPI_B_CallbackSet(WS_SPI_CTRL, spi_callback, NULL, &spi_cb_mem);
    if (FSP_SUCCESS != err) return err;

    /* 3. 构建查找表 + 复位段 */
    BuildLookupTable();
    WS_ClearResetBytes();

    /* 4. 上电全灭 (发送全 0 帧) */
    for (uint16_t i = 0; i < WS2812_NUM_LEDS; i++)
    {
        WS_SetPixelBuf(i, 0, 0, 0);
    }
    WS_Show();

    g_ws2812_ready = true;
    g_effect_idx = 0;

    return FSP_SUCCESS;
}

/* ============================================================
 *  WS2812_RunEffect — 主循环入口
 *
 *  每次调用运行一个完整动画效果, 然后自动切换到下一个。
 *  由 WS2812_Task 每 ~30ms 周期调用 (但效果内部自带延时,
 *  实际每次调用会阻塞数百毫秒直到效果完成)。
 *
 *  效果循环: RainWater → ColorScan → Chase → RainBreath → ...
 * ============================================================ */
void WS2812_RunEffect(void)
{
    if (!g_ws2812_ready) return;

    switch (g_effect_idx)
    {
        case 0:
            Effect_RainWater(25);
            vTaskDelay(pdMS_TO_TICKS(200));
            break;
        case 1:
            Effect_ColorScan(3, 40);
            vTaskDelay(pdMS_TO_TICKS(200));
            break;
        case 2:
            Effect_Chase(50);
            vTaskDelay(pdMS_TO_TICKS(200));
            break;
        case 3:
            Effect_RainBreath();
            vTaskDelay(pdMS_TO_TICKS(300));
            break;
        default:
            break;
    }

    g_effect_idx = (g_effect_idx + 1) % 4;
}

/* ============================================================
 *  WS2812_SetColor — 全带纯色 (无动画)
 * ============================================================ */
void WS2812_SetColor(uint8_t R, uint8_t G, uint8_t B)
{
    for (uint16_t i = 0; i < WS2812_NUM_LEDS; i++)
    {
        WS_SetPixelBuf(i, G, R, B);
    }
    WS_Show();
}

/* ============================================================
 *  WS2812_RunState — 状态驱动主循环
 *
 *  优先级: 手动覆盖 > 机械臂(蓝) > 小车(绿) > 空闲(白)
 *  每次调用阻塞 ~30ms (vTaskDelay)
 * ============================================================ */
void WS2812_RunState(void)
{
    if (!g_ws2812_ready) return;

    /* 1. 运动状态优先: 只要动起来就清除手动模式 */
    if (g_arm_moving || g_car_moving)
    {
        g_manual_override = false;
    }

    /* 2. 始终检查灯带队列 (新颜色命令可随时覆盖) */
    {
        cmd_msg_t light_cmd;
        if (xQueueReceive(g_light_queue, &light_cmd, 0) == pdTRUE)
        {
            if (light_cmd.type == CMD_LIGHT_COLOR)
            {
                g_manual_override = true;
                g_manual_r = (uint8_t)light_cmd.arm_angles[0];
                g_manual_g = (uint8_t)light_cmd.arm_angles[1];
                g_manual_b = (uint8_t)light_cmd.arm_angles[2];
            }
        }
    }

    /* 3. 手动模式: 保持手动颜色 */
    if (g_manual_override)
    {
        WS2812_SetColor(g_manual_r, g_manual_g, g_manual_b);
        vTaskDelay(pdMS_TO_TICKS(30));
        return;
    }

    /* 4. 自动模式: 机械臂(蓝) > 小车(绿) > 空闲(白) */
    if (g_arm_moving)
    {
        WS2812_SetColor(0, 0, 255);   /* 蓝色 */
    }
    else if (g_car_moving)
    {
        WS2812_SetColor(0, 255, 0);   /* 绿色 */
    }
    else
    {
        WS2812_SetColor(255, 255, 255); /* 白色 */
    }

    vTaskDelay(pdMS_TO_TICKS(30));
}
