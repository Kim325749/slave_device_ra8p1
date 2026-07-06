/**
 * @file arm_task_entry_entry.c
 * @brief Arm_Task — 20ms 周期舵机控制
 *
 * 优先级: 3
 * 周期: 20ms (对齐 SG90 50Hz PWM 周期)
 *
 * arm_queue: 深度 10, 缓冲上位机连续下发的轨迹点
 * 每 20ms 消费一帧, 10 帧可缓冲 200ms 的轨迹数据。
 */

#include "arm_task_entry.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "common_data.h"
#include "ipc/ipc_manager.h"
#include "Handware/SG90.h"
#include "Handware/WS2812.h"

/** 发送灯带颜色命令 (内部辅助) */
static void arm_send_light_color(uint8_t r, uint8_t g, uint8_t b)
{
    cmd_msg_t lc;
    lc.type = CMD_LIGHT_COLOR;
    lc.arm_angles[0] = r;
    lc.arm_angles[1] = g;
    lc.arm_angles[2] = b;
    xQueueOverwrite(g_light_queue, &lc);
}

void arm_task_entry_entry(void *pvParameters) {
    FSP_PARAMETER_NOT_USED(pvParameters);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (1) {
        cmd_msg_t cmd;
        if (xQueueReceive(g_arm_queue, &cmd, 0) == pdTRUE) {
            if (cmd.type == CMD_ARM_ANGLES) {
                /* 机械臂开始移动 → 灯带蓝色 */
                arm_send_light_color(0, 0, 255);
                g_arm_moving = true;

                SG90_SetArmAngles(cmd.arm_angles[0],  /* BASE */
                                  cmd.arm_angles[1],  /* J1   */
                                  cmd.arm_angles[2],  /* J2   */
                                  cmd.arm_angles[3]); /* J3   */
            }
        }
        else
        {
            /* 无新指令 → 机械臂停止, 灯带恢复自动 */
            if (g_arm_moving)
            {
                g_arm_moving = false;
            }
        }
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(20));
    }
}
