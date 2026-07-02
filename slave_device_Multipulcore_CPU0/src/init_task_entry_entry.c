/**
 * @file init_task_entry_entry.c
 * @brief Init_Task — 一次性硬件初始化 + 上电归位 (FreeRTOS 移植版)
 *
 * 优先级: 6 (最高用户任务)
 * 生命周期: 一次性 → 自删除
 */

#include "init_task_entry.h"
#include "FreeRTOS.h"
#include "task.h"
#include "Handware/Motor.h"
#include "Handware/UART_CMD.h"
#include "Handware/PWM.h"
#include "Handware/SG90.h"
#include "Handware/ADC_Reader.h"
#include "Handware/WS2812.h"

void init_task_entry_entry(void *pvParameters) {
    FSP_PARAMETER_NOT_USED(pvParameters);

    /* ===== 阶段 1: 硬件初始化 ===== */
    Motor_Init();
    UART_CMD_Init();
    UART_CMD_SendStr("[INIT] Motor Done\r\n");
    SG90_Init();
    UART_CMD_SendStr("[INIT] SG90 Done\r\n");
    ADC_Init();
    UART_CMD_SendStr("[INIT] ADC Done\r\n");
    WS2812_Init();
    UART_CMD_SendStr("[INIT] WS2812 Done\r\n");

    /* ===== 阶段 2: 就绪信号 ===== */
    UART_CMD_SendStr("UART TX Test — Hello from RA8P1 CPU0!\r\n");
    vTaskDelay(pdMS_TO_TICKS(50));
    UART_CMD_SendStr("#RDY\r\n");

    /* ===== 阶段 3: ADC 测试 ===== */
    {
        uint16_t adc_val = 0;
        if (FSP_SUCCESS == ADC_ScanAndRead(ADC_CHANNEL_0, &adc_val)) {
            uint8_t buf[32];
            uint8_t n = 0;
            buf[n++] = '['; buf[n++] = 'A'; buf[n++] = 'D'; buf[n++] = 'C';
            buf[n++] = ' '; buf[n++] = 'T'; buf[n++] = 'E'; buf[n++] = 'S';
            buf[n++] = 'T'; buf[n++] = ']'; buf[n++] = ' ';
            if (adc_val >= 10000) { buf[n++] = '0' + (adc_val / 10000); adc_val %= 10000; }
            if (adc_val >= 1000)  { buf[n++] = '0' + (adc_val / 1000);  adc_val %= 1000; }
            buf[n++] = '0' + (adc_val / 100); adc_val %= 100;
            buf[n++] = '0' + (adc_val / 10);
            buf[n++] = '0' + (adc_val % 10);
            buf[n++] = '\r'; buf[n++] = '\n';
            UART_CMD_Send_Async(buf, n);
        } else {
            UART_CMD_SendStr("[ADC TEST] READ FAIL\r\n");
        }
    }

    /* ===== 阶段 4: 舵机上电归位 ===== */
    {
        uint16_t home_pos[6] = {
            SG90_HOME_BASE, SG90_HOME_J1, SG90_HOME_J2, SG90_HOME_J3,
            90, 90  /* CAM_P, CAM_T */
        };
        SG90_SetAllAnglesRampSeq(home_pos, 1, 20);
    }
    UART_CMD_SendStr("[SERVO] HOME 90 DONE\r\n");

    /* ===== 阶段 5: 就绪 ===== */
    UART_CMD_SendStr("[INIT] Ready — waiting for host commands\r\n");

    /* ===== 阶段 6: 自删除 ===== */
    vTaskDelete(NULL);
}
