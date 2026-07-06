/**
 * @file chassis_task_entry_entry.c
 * @brief Chassis_Task — 10ms 周期小车运动控制
 *
 * 优先级: 4
 * 周期: 10ms (vTaskDelayUntil)
 *
 * motor_queue: 深度 1, 永远执行最新指令
 * UART_RX_Task 使用 xQueueOverwrite 投递, 新指令直接覆盖旧指令。
 * 这确保了 STOP 指令立即生效, 不会被积压的旧指令延迟。
 */

#include "chassis_task_entry.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "common_data.h"
#include "ipc/ipc_manager.h"
#include "Handware/Motor.h"
#include "Handware/WS2812.h"

void chassis_task_entry_entry(void *pvParameters) {
    FSP_PARAMETER_NOT_USED(pvParameters);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (1) {
        /* 非阻塞读队列 (深度=1，永远读到最新指令) */
        cmd_msg_t cmd;
        if (xQueueReceive(g_motor_queue, &cmd, 0) == pdTRUE) {
            switch (cmd.type) {
                case CMD_MOTOR_FORWARD:     Motor_Forward(cmd.speed);    break;
                case CMD_MOTOR_BACKWARD:    Motor_Backward(cmd.speed);   break;
                case CMD_MOTOR_TURN_LEFT:   Motor_TurnLeft(cmd.speed);   break;
                case CMD_MOTOR_TURN_RIGHT:  Motor_TurnRight(cmd.speed);  break;
                case CMD_MOTOR_LEFT_SHIFT:  Motor_LeftShift(cmd.speed);  break;
                case CMD_MOTOR_RIGHT_SHIFT: Motor_RightShift(cmd.speed); break;
                case CMD_MOTOR_STOP:        Motor_Stop();                break;
                default: break;
            }
            /* 更新小车运动状态标志 */
            g_car_moving = (cmd.type != CMD_MOTOR_STOP);
        }
        /* 无新命令 → 保持当前运动状态不变 */

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(10));
    }
}
