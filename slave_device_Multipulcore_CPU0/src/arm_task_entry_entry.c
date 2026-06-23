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

void arm_task_entry_entry(void *pvParameters) {
    FSP_PARAMETER_NOT_USED(pvParameters);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (1) {
        cmd_msg_t cmd;
        if (xQueueReceive(g_arm_queue, &cmd, 0) == pdTRUE) {
            if (cmd.type == CMD_ARM_ANGLES) {
                SG90_SetArmAngles(cmd.arm_angles[0],  /* BASE */
                                  cmd.arm_angles[1],  /* J1   */
                                  cmd.arm_angles[2],  /* J2   */
                                  cmd.arm_angles[3]); /* J3   */
            }
        }
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(20));
    }
}
