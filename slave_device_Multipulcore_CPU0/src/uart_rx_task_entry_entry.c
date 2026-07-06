/**
 * @file uart_rx_task_entry_entry.c
 * @brief UART_RX_Task — 事件驱动串口接收 + 双协议解析 + 队列分发
 *
 * 优先级: 5
 * 唤醒方式: Binary Semaphore (ISR Give → Task Take)
 *
 * 支持协议:
 *   $ARM,<BASE>,<J1>,<J2>,<J3>\r\n                    → arm_queue
 *   $CAR,<CMD>,<SPEED>\r\n                             → motor_queue
 *     CMD: FORWARD / BACKWARD / LEFT / RIGHT
 *          ROTATE_LEFT / ROTATE_RIGHT / STOP
 */

#include "uart_rx_task_entry.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include "queue.h"
#include "common_data.h"
#include "Handware/UART_CMD.h"
#include "Handware/SG90.h"
#include "ipc/ipc_manager.h"
#include <string.h>
#include <stdio.h>

/* 上位机速度 → 电机占空比 (直接映射, limit_speed 自动钳位 0.4~0.8) */
static float speed_pct_to_duty(uint8_t pct)
{
    if (pct > 100) pct = 100;
    return (float)pct / 100.0f;
}

/* 单行TX字符串发送封装 — 使用 UART_CMD_Send_Async 确保 kick-start TX */
static void uart_tx_send_str(const char *str)
{
    if(str == NULL || *str == '\0') return;
    UART_CMD_Send_Async((uint8_t *)str, (uint32_t)strlen(str));
}

/* ================================================================
 *  字符串解析辅助函数 (从 line_buf 解析, 替代环形缓冲区解析器)
 *  原因: UART_RX_Task 已把环形缓冲区数据取出拼成完整行,
 *        再调原解析器从环形缓冲区读会读到空数据 (Bug 2 修复)
 * ================================================================ */

/** 从 "$ARM,<BASE>,<J1>,<J2>,<J3>" 字符串解析 4 轴角度 (支持负号) */
static int arm_parse_str(const char *str, uint16_t angles[ARM_AXIS_COUNT])
{
    const char *p = str + 5;           /* 跳过 "$ARM," */
    for (int i = 0; i < ARM_AXIS_COUNT; i++)
    {
        while (*p == ' ' || *p == '\t') p++;

        int8_t  negative  = 0;
        if (*p == '-') { negative = 1; p++; }

        uint16_t acc = 0;
        uint8_t  has = 0;
        while (*p >= '0' && *p <= '9')
        {
            acc = acc * 10 + (uint16_t)(*p - '0');
            if (acc > 999) acc = 999;
            has = 1;
            p++;
        }
        if (!has) return -1;           /* 缺数值 → 格式错误 */

        /* 上位机角度 → 舵机角度: servo = home_offset + dir × host_angle, 钳位 0~180 */
        int16_t host  = negative ? -(int16_t)acc : (int16_t)acc;
        int16_t servo = (int16_t)g_sg90_arm_home_offset[i]
                      + (int16_t)g_sg90_arm_dir[i] * host;
        if (servo < 0)   servo = 0;
        if (servo > 180) servo = 180;
        angles[i] = (uint16_t)servo;

        while (*p == ' ' || *p == '\t') p++;
        if (i < ARM_AXIS_COUNT - 1)
        {
            if (*p != ',') return -1;  /* 缺分隔符 */
            p++;
        }
    }
    return 0;                          /* 成功 */
}

/** 从 "$CAR,<CMD>,<SPEED>" 字符串解析命令和速度 */
static int car_parse_str(const char *str, uint8_t *cmd_out, uint8_t *speed_out)
{
    const char *p = str + 5;           /* 跳过 "$CAR," */

    /* 读取命令字符串 */
    char cmd_buf[16];
    uint8_t cmd_len = 0;
    while (*p != ',' && *p != '\r' && *p != '\n' && *p != '\0' && cmd_len < 15)
        cmd_buf[cmd_len++] = *p++;
    if (*p != ',') return -1;
    p++;

    /* 匹配命令 (与 car_match_cmd 逻辑一致) */
    int match = -1;
    if      (cmd_len==7  && 0==memcmp(cmd_buf,"FORWARD",7))      match = 0;
    else if (cmd_len==8  && 0==memcmp(cmd_buf,"BACKWARD",8))     match = 1;
    else if (cmd_len==4  && 0==memcmp(cmd_buf,"LEFT",4))         match = 2;
    else if (cmd_len==5  && 0==memcmp(cmd_buf,"RIGHT",5))        match = 3;
    else if (cmd_len==11 && 0==memcmp(cmd_buf,"ROTATE_LEFT",11)) match = 4;
    else if (cmd_len==12 && 0==memcmp(cmd_buf,"ROTATE_RIGHT",12))match = 5;
    else if (cmd_len==4  && 0==memcmp(cmd_buf,"STOP",4))         match = 6;
    if (match < 0) return -1;
    *cmd_out = (uint8_t)match;

    /* 解析速度 (0~100) */
    uint16_t speed = 0;
    while (*p >= '0' && *p <= '9')
    {
        speed = speed * 10 + (uint16_t)(*p - '0');
        if (speed > 100) speed = 100;
        p++;
    }
    *speed_out = (uint8_t)speed;
    return 0;
}

/* ================================================================
 *  UART_RX_Task 主入口
 *
 *  ★ 关键设计: while(rx_buf_read) 内绝不 break!
 *  每遇到 \n 就处理一帧，然后 line_idx=0 继续读下一帧，
 *  一次唤醒榨干环形缓冲区里的所有数据。
 * ================================================================ */
void uart_rx_task_entry_entry(void *pvParameters)
{
    FSP_PARAMETER_NOT_USED(pvParameters);

    static uint8_t  line_buf[128];
    static uint16_t line_idx = 0;
    const  uint16_t line_max_len = sizeof(line_buf);

    while (1)
    {
        /* 阻塞等待 ISR 唤醒 */
        xSemaphoreTake(g_uart_semaphore, portMAX_DELAY);

        uint8_t ch;

        /* ===== 2. 疯狂榨干环形缓冲区 (绝不 break 提前退出!) ===== */
        while (rx_buf_read(&ch))
        {
            /* 收到 '$' 无条件重启行拼装, 丢弃之前的脏数据 */
            if (ch == '$')
            {
                line_idx = 0;
            }

            /* 缓存溢出防爆保护 */
            if (line_idx >= line_max_len - 1)
            {
                line_idx = 0;
                continue;
            }

            line_buf[line_idx++] = ch;

            /* ===== 3. 检测帧结束: 只要遇到 \n 就认为一帧结束 ===== */
            if (ch == '\n')
            {
                /* 兼容 \r\n 和纯 \n: 抹掉行尾 \r */
                if (line_idx >= 2 && line_buf[line_idx - 2] == '\r')
                {
                    line_buf[line_idx - 2] = '\0';  /* 覆盖 \r */
                }
                else
                {
                    line_buf[line_idx - 1] = '\0';  /* 覆盖 \n */
                }

                /* --- 整行回显输出 (调试用) --- */
                uart_tx_send_str((const char *)line_buf);
                uart_tx_send_str("\r\n");

                /* ===== 4. 协议帧解析 + 队列分发 ===== */
                if (0 == strncmp((const char *)line_buf, "$ARM,", 5))
                {
                    uint16_t angles[ARM_AXIS_COUNT];
                    if (0 == arm_parse_str((const char *)line_buf, angles))
                    {
                        cmd_msg_t cmd;
                        cmd.type = CMD_ARM_ANGLES;
                        memcpy(cmd.arm_angles, angles, sizeof(angles));
                        xQueueSend(g_arm_queue, &cmd, pdMS_TO_TICKS(100));
                        uart_tx_send_str("#OK\r\n");
                    }
                    else
                    {
                        uart_tx_send_str("#ERR\r\n");
                    }
                }
                else if (0 == strncmp((const char *)line_buf, "$CAR,", 5))
                {
                    uint8_t car_cmd, car_speed;
                    if (0 == car_parse_str((const char *)line_buf, &car_cmd, &car_speed))
                    {
                        cmd_msg_t cmd;
                        cmd.speed = speed_pct_to_duty(car_speed);

                        static const cmd_type_t car_map[] = {
                            CMD_MOTOR_FORWARD,      /* 0: FORWARD      */
                            CMD_MOTOR_BACKWARD,     /* 1: BACKWARD     */
                            CMD_MOTOR_LEFT_SHIFT,   /* 2: LEFT         */
                            CMD_MOTOR_RIGHT_SHIFT,  /* 3: RIGHT        */
                            CMD_MOTOR_TURN_LEFT,    /* 4: ROTATE_LEFT  */
                            CMD_MOTOR_TURN_RIGHT,   /* 5: ROTATE_RIGHT */
                            CMD_MOTOR_STOP,         /* 6: STOP         */
                        };
                        if (car_cmd < sizeof(car_map) / sizeof(car_map[0]))
                            cmd.type = car_map[car_cmd];
                        else
                            cmd.type = CMD_MOTOR_STOP;

                        xQueueOverwrite(g_motor_queue, &cmd);
                        uart_tx_send_str("#CAR_OK\r\n");
                    }
                    else
                    {
                        uart_tx_send_str("#CAR_ERR\r\n");
                    }
                }
                else if (0 == strncmp((const char *)line_buf, "$LIGHT,", 7))
                {
                    /* 解析 $LIGHT,R,G,B\n */
                    const char *p = (const char *)line_buf + 7;
                    uint8_t rgb[3];
                    uint8_t parse_ok = 1;
                    do {
                        for (int i = 0; i < 3; i++)
                        {
                            while (*p == ' ' || *p == '\t') p++;
                            uint16_t val = 0;
                            uint8_t has = 0;
                            while (*p >= '0' && *p <= '9')
                            {
                                val = val * 10 + (uint16_t)(*p - '0');
                                if (val > 255) val = 255;
                                has = 1;
                                p++;
                            }
                            if (!has) { parse_ok = 0; break; }
                            rgb[i] = (uint8_t)val;
                            while (*p == ' ' || *p == '\t') p++;
                            if (i < 2 && *p != ',') { parse_ok = 0; break; }
                            if (i < 2) p++;
                        }
                    } while (0);

                    if (parse_ok)
                    {
                        cmd_msg_t cmd;
                        cmd.type = CMD_LIGHT_COLOR;
                        cmd.arm_angles[0] = rgb[0];  /* R */
                        cmd.arm_angles[1] = rgb[1];  /* G */
                        cmd.arm_angles[2] = rgb[2];  /* B */
                        xQueueOverwrite(g_light_queue, &cmd);
                        uart_tx_send_str("#LIGHT_OK\r\n");
                    }
                    else
                    {
                        uart_tx_send_str("#LIGHT_ERR\r\n");
                    }
                }
                else
                {
                    uart_tx_send_str("#UNK\r\n");
                }

                /* ★ 最关键: 当前行处理完, 清零索引。
                 * 仍在 while(rx_buf_read) 循环内, 自动继续读下一帧! */
                line_idx = 0;
            }
        }
    }
}
