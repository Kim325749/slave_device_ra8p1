/**
 * @file ADC_Reader.c
 * @brief RA8P1 ADC 读数模块实现
 */

#include "ADC_Reader.h"

static bool g_adc_ready = false;

/* ============================================================
 *  ADC 初始化
 * ============================================================ */
fsp_err_t ADC_Init(void)
{
    if (g_adc_ready) return FSP_SUCCESS;

    fsp_err_t    err;
    adc_status_t status;

    /* 1. 打开 ADC 模块 */
    err = g_adc0.p_api->open(g_adc0.p_ctrl, g_adc0.p_cfg);
    if (FSP_SUCCESS != err) return err;

    /* 2. 配置扫描组和通道 */
    err = g_adc0.p_api->scanCfg(g_adc0.p_ctrl, g_adc0.p_channel_cfg);
    if (FSP_SUCCESS != err) return err;

    /* 3. ☆ 校准 ADC (非阻塞, 轮询等待完成) — 不校准读数永远是 0 */
    err = g_adc0.p_api->calibrate(g_adc0.p_ctrl, NULL);
    if (FSP_SUCCESS != err) return err;

    {
        uint32_t timeout = 0;
        do {
            err = g_adc0.p_api->scanStatusGet(g_adc0.p_ctrl, &status);
            if (FSP_SUCCESS != err) return err;
            timeout++;
        } while (ADC_STATE_CALIBRATION_IN_PROGRESS == status.state && timeout < 10000000);
    }

    g_adc_ready = true;
    return FSP_SUCCESS;
}

/* ============================================================
 *  单次扫描 + 读数
 * ============================================================ */
fsp_err_t ADC_ScanAndRead(adc_channel_t channel, uint16_t *p_value)
{
    if (!p_value) return FSP_ERR_INVALID_POINTER;

    fsp_err_t    err;
    adc_status_t status;

    /* 1. 确保上次扫描完全停止，清除硬件触发状态 */
    g_adc0.p_api->scanStop(g_adc0.p_ctrl);

    /* 2. 软件触发启动 Group 0 扫描 */
    err = g_adc0.p_api->scanGroupStart(g_adc0.p_ctrl, ADC_GROUP_MASK_0);
    if (FSP_SUCCESS != err) return err;

    /* 3. 两阶段轮询: 先等扫描开始，再等扫描结束
     *    避免 scanGroupStart 后 ADSR 寄存器更新延迟导致的竞态条件
     *    (ADSR 尚未置位就立即读到 IDLE，循环提前退出) */
    {
        uint32_t timeout = 0;
        /* 阶段 A: 等待 ADSR 置位，确认扫描已启动 */
        do {
            err = g_adc0.p_api->scanStatusGet(g_adc0.p_ctrl, &status);
            if (FSP_SUCCESS != err) {
                g_adc0.p_api->scanStop(g_adc0.p_ctrl);
                return err;
            }
            timeout++;
        } while (ADC_STATE_SCAN_IN_PROGRESS != status.state && timeout < 1000000);

        /* 阶段 B: 等待 ADSR 清零，确认扫描完成 */
        timeout = 0;
        do {
            err = g_adc0.p_api->scanStatusGet(g_adc0.p_ctrl, &status);
            if (FSP_SUCCESS != err) {
                g_adc0.p_api->scanStop(g_adc0.p_ctrl);
                return err;
            }
            timeout++;
        } while (ADC_STATE_IDLE != status.state && timeout < 1000000);
    }

    /* 4. 直接读取 ADDR 硬件寄存器 (绕过 read/read32 API 排查) */
    {
        volatile uint32_t *p_addr = (volatile uint32_t *)&R_ADC_B->ADDR[channel];
        uint32_t raw = *p_addr;
        *p_value = (uint16_t)(raw & 0xFFFF);
        err = (raw & R_ADC_B0_ADDR_ERR_Msk) ? FSP_ERR_INVALID_DATA : FSP_SUCCESS;
    }

    /* 5. 停止扫描，释放硬件以便下次触发 */
    g_adc0.p_api->scanStop(g_adc0.p_ctrl);

    return err;
}
