/**
 * @file hw_instances.h
 * @brief Hardware instance extern declarations for FreeRTOS project
 *
 * In the e2studio FreeRTOS project, hardware instances are distributed across
 * generated task entry files. This header provides:
 *   1. FSP driver type includes (GPT / UART / SPI / ADC / IOPORT)
 *   2. Unified extern declarations so driver code can access hardware instances
 *
 * Include this header from all hardware driver files (SG90.c, PWM.c, etc.)
 * instead of including individual FSP headers.
 */
#ifndef HW_INSTANCES_H_
#define HW_INSTANCES_H_

#include "hal_data.h"

/* ---- FSP driver type headers ---- */
#include "r_gpt.h"
#include "r_sci_b_uart.h"
#include "r_spi_b.h"
#include "r_adc_b.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- GPT Timer Control Blocks ---- */
extern gpt_instance_ctrl_t g_timer1_ctrl;
extern gpt_instance_ctrl_t g_timer3_ctrl;
extern gpt_instance_ctrl_t g_timer5_ctrl;
extern gpt_instance_ctrl_t g_timer6_ctrl;
extern gpt_instance_ctrl_t g_timer9_ctrl;

/* ---- GPT Timer Configs ---- */
extern const timer_cfg_t g_timer1_cfg;
extern const timer_cfg_t g_timer3_cfg;
extern const timer_cfg_t g_timer5_cfg;
extern const timer_cfg_t g_timer6_cfg;
extern const timer_cfg_t g_timer9_cfg;

/* ---- UART ---- */
extern sci_b_uart_instance_ctrl_t g_uart4_ctrl;
extern const uart_cfg_t g_uart4_cfg;

/* ---- SPI ---- */
extern spi_b_instance_ctrl_t g_spi1_ctrl;
extern const spi_cfg_t g_spi1_cfg;
extern const spi_instance_t g_spi1;

/* ---- ADC ---- */
extern const adc_instance_t g_adc0;

/* ---- IOPORT ---- */
extern ioport_instance_ctrl_t g_ioport_ctrl;

#ifdef __cplusplus
}
#endif

#endif /* HW_INSTANCES_H_ */
