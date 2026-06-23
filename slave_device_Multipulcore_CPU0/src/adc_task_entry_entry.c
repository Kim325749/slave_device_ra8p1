/**
 * @file adc_task_entry_entry.c
 * @brief ADC_Task — 500ms 周期 ADC 采集 + 上报
 *
 * 优先级: 2 (与 WS2812_Task 同优先级)
 * 周期: 500ms
 *
 * 采集 AN000 通道, 拼接 "$ADC,<value>\r\n" 字符串,
 * 通过 TX Queue 发送, 绝不阻塞高优先级的 UART_RX_Task。
 */

#include "adc_task_entry.h"
#include "FreeRTOS.h"
#include "task.h"
#include "Handware/ADC_Reader.h"
#include "Handware/UART_CMD.h"

void adc_task_entry_entry(void *pvParameters) {
    FSP_PARAMETER_NOT_USED(pvParameters);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (1) {
        uint16_t adc_val = 0;
        if (FSP_SUCCESS == ADC_ScanAndRead(ADC_CHANNEL_0, &adc_val)) {
            uint8_t buf[16];
            uint8_t n = 0;

            /* 手动拼接 "$ADC," 前缀 */
            buf[n++] = '$'; buf[n++] = 'A'; buf[n++] = 'D'; buf[n++] = 'C'; buf[n++] = ',';

            /* uint16_t → ASCII (最大 5 位) */
            if (adc_val >= 10000) { buf[n++] = '0' + (adc_val / 10000); adc_val %= 10000; }
            if (adc_val >= 1000)  { buf[n++] = '0' + (adc_val / 1000);  adc_val %= 1000; }
            buf[n++] = '0' + (adc_val / 100); adc_val %= 100;
            buf[n++] = '0' + (adc_val / 10);
            buf[n++] = '0' + (adc_val % 10);
            buf[n++] = '\r'; buf[n++] = '\n';

            UART_CMD_Send_Async(buf, n);
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(500));
    }
}
