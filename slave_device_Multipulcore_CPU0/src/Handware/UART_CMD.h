/**
 * @file UART_CMD.h
 * @brief 串口通信 + 伺服指令解析 (FreeRTOS 移植版)
 *
 * 硬件: SCI4 UART (P414 RXD / P415 TXD), 115200 bps
 * 接收: 中断 + 环形缓冲区 (256 字节) + Binary Semaphore 唤醒
 * 发送: TX Queue → TX ISR 消费 (消除优先级反转)
 *
 * 上位机协议帧:
 *   $ARM,<BASE>,<J1>,<J2>,<J3>\r\n            — 机械臂 4 轴角度
 *   $CAR,<CMD>,<SPEED>\r\n                     — 小车运动控制
 *     CMD: FORWARD / BACKWARD / LEFT / RIGHT / ROTATE_LEFT / ROTATE_RIGHT / STOP
 *     SPEED: 0~100 (%)
 */
#ifndef UART_CMD_H
#define UART_CMD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- 机械臂轴数（上位机下发 4 轴） ---- */
#define ARM_AXIS_COUNT      4

/* ---- 协议帧解析返回码 ---- */
#define SERVO_PARSE_OK       0   /* 成功解析一帧 */
#define SERVO_PARSE_NONE     1   /* 尚无完整帧，继续等待 */
#define SERVO_PARSE_ERR     -1   /* 帧格式错误 */

/* ---- 帧缓冲区最大长度 ---- */
#define SERVO_FRAME_MAX      64

/* ---- 环形缓冲区大小 ---- */
#define RX_BUF_SIZE          256

/* ================================================================
 *  低级 UART 接口
 * ================================================================ */

/** 初始化串口 (SCI4, 115200 baud, 中断接收) */
void UART_CMD_Init(void);

/** 同步发送 (阻塞等待 TX 完成, 直接写硬件) */
uint32_t UART_CMD_Send(uint8_t *p_data, uint32_t length);

/** 异步发送: 字节入 tx_queue, 由 TX ISR 消费 (FreeRTOS 运行时推荐) */
void UART_CMD_Send_Async(uint8_t *p_data, uint32_t length);

/** 异步发送字符串 (以 '\0' 结尾) */
void UART_CMD_SendStr(const char *str);

/** 从串口环形缓冲区读取数据（非阻塞），返回实际读取字节数 */
uint32_t UART_CMD_Recv(uint8_t *p_data, uint32_t length);

/* ================================================================
 *  诊断计数器 (ISR 中递增, 暴露给其他模块读取)
 * ================================================================ */

extern volatile uint32_t g_diag_rx_complete;
extern volatile uint32_t g_diag_rx_char;
extern volatile uint32_t g_diag_rx_err;
extern volatile uint32_t g_diag_tx_complete;

/* ================================================================
 *  机械臂指令解析（$ARM 帧）
 * ================================================================ */

/**
 * 伺服指令解析 — 从 UART 环形缓冲区逐字节读取并解析 $ARM 帧
 *
 * @param angles_out  [输出] 解析成功后存放 4 轴角度（BASE/J1/J2/J3），单位 °
 * @return SERVO_PARSE_OK   成功解析一帧
 *         SERVO_PARSE_NONE 尚无完整帧
 *         SERVO_PARSE_ERR  帧格式错误
 */
int Servo_CMD_Parse(uint16_t angles_out[ARM_AXIS_COUNT]);

/* ================================================================
 *  小车指令解析（$CAR 帧）
 * ================================================================ */

#define CAR_PARSE_OK        0
#define CAR_PARSE_NONE      1
#define CAR_PARSE_ERR      -1

/**
 * 小车指令解析 — 解析 $CAR,<CMD>,<SPEED>\r\n 帧
 *
 * @param cmd_out   [输出] 0=FORWARD 1=BACKWARD 2=LEFT 3=RIGHT
 *                         4=ROTATE_LEFT 5=ROTATE_RIGHT 6=STOP
 * @param speed_out [输出] 速度百分比 0~100
 * @return CAR_PARSE_OK/ERR/NONE
 */
int Car_CMD_Parse(uint8_t *cmd_out, uint8_t *speed_out);

/* ================================================================
 *  环形缓冲区操作 (供 UART_RX_Task 使用)
 * ================================================================ */

/** 从环形缓冲区读取一个字节，返回 1=成功 0=无数据 */
uint8_t rx_buf_read(uint8_t *byte);

/** 回退一个字节到环形缓冲区 */
void rx_buf_unread(void);

#ifdef __cplusplus
}
#endif

#endif
