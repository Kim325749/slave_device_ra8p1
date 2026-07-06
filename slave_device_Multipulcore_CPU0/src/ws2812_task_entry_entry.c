/**
 * @file ws2812_task_entry_entry.c
 * @brief WS2812_Task — LED 状态指示任务
 *
 * 优先级: 2 (与 Arm_Task 同优先级, 时间片轮转)
 *
 * 根据小车/机械臂运动状态自动切换灯带颜色:
 *   空闲 → 白色, 小车移动 → 绿色, 机械臂移动 → 蓝色
 * 支持 $LIGHT,R,G,B\n 手动覆盖颜色。
 */

#include "ws2812_task_entry.h"
#include "FreeRTOS.h"
#include "task.h"
#include "Handware/WS2812.h"

void ws2812_task_entry_entry(void *pvParameters) {
    FSP_PARAMETER_NOT_USED(pvParameters);

    while (1) {
        WS2812_RunState();
    }
}
