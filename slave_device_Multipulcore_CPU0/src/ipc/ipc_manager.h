/**
 * @file ipc_manager.h
 * @brief IPC 命令定义 — cmd_type_t / cmd_msg_t
 *
 * 同步对象句柄 (g_uart_semaphore, g_tx_queue, g_motor_queue, g_arm_queue)
 * 已在 common_data.h 中声明, 在 common_data.c 中定义。
 * 本文件仅定义命令类型和消息结构体。
 */
#ifndef IPC_MANAGER_H
#define IPC_MANAGER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- 命令类型 ---- */
typedef enum {
    CMD_ARM_ANGLES = 0,
    CMD_MOTOR_FORWARD,
    CMD_MOTOR_BACKWARD,
    CMD_MOTOR_TURN_LEFT,
    CMD_MOTOR_TURN_RIGHT,
    CMD_MOTOR_LEFT_SHIFT,
    CMD_MOTOR_RIGHT_SHIFT,
    CMD_MOTOR_STOP,
    CMD_LIGHT_COLOR,
} cmd_type_t;

/* ---- 命令消息 (16 bytes, 对齐 motor_queue/arm_queue 的元素大小) ---- */
typedef struct {
    cmd_type_t type;
    float      speed;
    uint16_t   arm_angles[4];
} cmd_msg_t;

#ifdef __cplusplus
}
#endif

#endif /* IPC_MANAGER_H */
