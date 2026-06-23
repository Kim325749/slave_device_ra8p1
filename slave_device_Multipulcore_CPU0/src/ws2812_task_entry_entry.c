/**
 * @file ws2812_task_entry_entry.c
 * @brief WS2812_Task — LED 动画任务
 *
 * 优先级: 2 (与 Arm_Task 同优先级, 时间片轮转)
 *
 * 每次调用 WS2812_RunEffect() 运行一个完整动画效果,
 * 效果内部自带延时 (vTaskDelay), 完成后自动切换到下一个效果。
 */

#include "ws2812_task_entry.h"
#include "FreeRTOS.h"
#include "task.h"
#include "Handware/WS2812.h"

void ws2812_task_entry_entry(void *pvParameters) {
    FSP_PARAMETER_NOT_USED(pvParameters);

    while (1) {
        /* 运行一个完整动画效果 (阻塞直到完成, 内部使用 vTaskDelay) */
        WS2812_RunEffect();
    }
}
