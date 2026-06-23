/**
 * @file ADC_Reader.h
 * @brief RA8P1 ADC 读数模块 (ADC_B, g_adc0)
 *
 * 使用方式:
 *   1. ADC_Init()          — 初始化 (一次)
 *   2. ADC_ScanAndRead()   — 触发扫描 + 等待完成 + 返回读数
 */

#ifndef ADC_READER_H_
#define ADC_READER_H_

#include "hw_instances.h"

/* ============================================================
 *  公开接口
 * ============================================================ */

/** 初始化 ADC (打开 + 配置扫描) */
fsp_err_t ADC_Init(void);

/** 组合操作: 软件触发一次扫描 → 等待完成 → 读取指定通道值
 *  @param channel  物理通道 (ADC_CHANNEL_0 ~ 28)
 *  @param p_value  输出: 12-bit ADC 原始值 (0~4095)
 *  @return FSP_SUCCESS 成功
 */
fsp_err_t ADC_ScanAndRead(adc_channel_t channel, uint16_t *p_value);

#endif
