/*
 * UART_CMD.c — 串口收发 + $ARM 帧协议解析 (FreeRTOS 移植版)
 *
 * 硬件配置：
 *   外设：SCI4 (SCI_B_UART)
 *   引脚：P414(RXD), P415(TXD)
 *   波特率：115200 bps
 *
 * 接收方式：中断接收 + 环形缓冲区 + Binary Semaphore 唤醒 UART_RX_Task
 * 发送方式：TX Queue → TX ISR 消费 (消除优先级反转)
 *
 * 上位机帧格式: $ARM,<BASE>,<J1>,<J2>,<J3>\r\n
 * RA8P1 响应:
 *   #OK\r\n  — 帧解析成功
 *   #ERR\r\n — 帧格式错误
 */

#include "UART_CMD.h"
#include "hw_instances.h"
#include "r_sci_b_uart.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include "queue.h"
#include "common_data.h"
#include "SG90.h"
#include <string.h>

/* ================================================================
 *  环形接收缓冲区
 * ================================================================ */
static uint8_t  g_rx_buf[RX_BUF_SIZE];
static volatile uint16_t g_rx_head = 0;   /* ISR 写入位置 */
static volatile uint16_t g_rx_tail = 0;   /* 主循环读取位置 */
static uint8_t  g_rx_byte;                /* 单字节接收缓冲 */

/* ================================================================
 *  TX 状态 (替代原 g_tx_busy)
 * ================================================================ */
static volatile bool g_tx_active = false;

/* ================================================================
 *  诊断计数器 (ISR 中递增, 可在任务中读取)
 * ================================================================ */
volatile uint32_t g_diag_rx_complete = 0;
volatile uint32_t g_diag_rx_char     = 0;
volatile uint32_t g_diag_rx_err      = 0;
volatile uint32_t g_diag_tx_complete = 0;

/* ================================================================
 *  环形缓冲区操作 (公开, 供 UART_RX_Task 使用)
 * ================================================================ */

/* 从环形缓冲区读取一个字节，返回 1=成功 0=无数据 */
uint8_t rx_buf_read(uint8_t *byte)
{
    if (g_rx_head == g_rx_tail) return 0;
    *byte = g_rx_buf[g_rx_tail];
    g_rx_tail = (g_rx_tail + 1) & (RX_BUF_SIZE - 1);
    return 1;
}

/* 回退一个字节到环形缓冲区（tail 指针回退） */
void rx_buf_unread(void)
{
    g_rx_tail = (g_rx_tail - 1) & (RX_BUF_SIZE - 1);
}

/* ================================================================
 *  UART 中断回调 (全局符号, 被 g_uart4_cfg 引用)
 *
 *  ★ RX: 无条件 Give Binary Semaphore (见 MIGRATION_PLAN 3.3 节)
 *  ★ TX: 从 g_tx_queue 取下一个字节发送, 队列空则停止
 * ================================================================ */
void uart_callback(uart_callback_args_t *p_args)
{
    BaseType_t higher_priority_task_woken = pdFALSE;

    /* ===== RX_COMPLETE: Read 就绪, 数据在 g_rx_byte ===== */
    if (p_args->event == UART_EVENT_RX_COMPLETE) {
        g_diag_rx_complete++;
        uint16_t next = (g_rx_head + 1) & (RX_BUF_SIZE - 1);
        if (next != g_rx_tail) {
            g_rx_buf[g_rx_head] = g_rx_byte;
            g_rx_head = next;
        }
        xSemaphoreGiveFromISR(g_uart_semaphore, &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
        R_SCI_B_UART_Read(&g_uart4_ctrl, &g_rx_byte, 1);
    }

    /* ===== RX_CHAR: Read 未就绪, 数据在 p_args->data ===== */
    if (p_args->event == UART_EVENT_RX_CHAR) {
        g_diag_rx_char++;
        uint16_t next = (g_rx_head + 1) & (RX_BUF_SIZE - 1);
        if (next != g_rx_tail) {
            g_rx_buf[g_rx_head] = (uint8_t)(p_args->data & 0xFF);
            g_rx_head = next;
        }
        xSemaphoreGiveFromISR(g_uart_semaphore, &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
        R_SCI_B_UART_Read(&g_uart4_ctrl, &g_rx_byte, 1);
    }

    /* ===== RX Error (Framing/Parity/Overrun/Break): 数据仍在 p_args->data, 抢救! ===== */
    if (p_args->event & (UART_EVENT_ERR_PARITY | UART_EVENT_ERR_FRAMING |
                         UART_EVENT_ERR_OVERFLOW | UART_EVENT_BREAK_DETECT)) {
        g_diag_rx_err++;
        /* ERI ISR 已读 RDR, 数据通过 p_args->data 传递, 不能丢弃 */
        uint16_t next = (g_rx_head + 1) & (RX_BUF_SIZE - 1);
        if (next != g_rx_tail) {
            g_rx_buf[g_rx_head] = (uint8_t)(p_args->data & 0xFF);
            g_rx_head = next;
        }
        xSemaphoreGiveFromISR(g_uart_semaphore, &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
        /* 重新武装, 否则后续字节也都会走 Error 路径 */
        R_SCI_B_UART_Read(&g_uart4_ctrl, &g_rx_byte, 1);
    }

    /* ===== TX_COMPLETE: 从 tx_queue 取下一个字节发送 ===== */
    if (p_args->event == UART_EVENT_TX_COMPLETE) {
        g_diag_tx_complete++;
        uint8_t byte;
        if (xQueueReceiveFromISR(g_tx_queue, &byte, &higher_priority_task_woken) == pdTRUE) {
            R_SCI_B_UART_Write(&g_uart4_ctrl, &byte, 1);
            portYIELD_FROM_ISR(higher_priority_task_woken);
        } else {
            g_tx_active = false;  /* 队列空，停止发送 */
        }
    }
}

/* ================================================================
 *  UART_CMD_Init
 * ================================================================ */
void UART_CMD_Init(void)
{
    fsp_err_t err;

    err = R_SCI_B_UART_Open(&g_uart4_ctrl, &g_uart4_cfg);
    if (FSP_SUCCESS != err) {
        while (1) { }
    }

    /* TX 上拉稳定延时 50ms，防止浮空导致起始位误判 */
    vTaskDelay(pdMS_TO_TICKS(50));

    /* 显式注册回调 — 与裸机版本保持一致，确保回调正确注册 */
    R_SCI_B_UART_CallbackSet(&g_uart4_ctrl, uart_callback, NULL, NULL);

    /* 启动单字节中断接收 */
    R_SCI_B_UART_Read(&g_uart4_ctrl, &g_rx_byte, 1);
}

/* ================================================================
 *  UART_CMD_RxPollTest — 硬件直读诊断 (绕过中断/FreeRTOS)
 *
 *  直接读 SCI4 SSR.RDRF → RDR, 测试硬件层是否收到数据.
 *  返回: ≥0 = 收到的字节,  -1 = 无数据
 * ================================================================ */
int UART_CMD_RxPollTest(void)
{
    /* 通过 FSP 实例访问 SCI4 寄存器 */
    R_SCI_B0_Type * p_reg = g_uart4_ctrl.p_reg;

    /* RA8P1 SCI_B: RDRF 在 CSR 寄存器 bit31 */
    if (p_reg->CSR & R_SCI_B0_CSR_RDRF_Msk)
    {
        return (int)(p_reg->RDR_BY & 0xFF);
    }
    return -1;
}

/* ================================================================
 *  UART_CMD_Send — 同步发送 (直接写硬件, 保留兼容)
 *
 *  注意: 此函数会 busy-wait 等待 TX 完成, 仅建议在初始化阶段使用。
 *  运行时发送请使用 UART_CMD_Send_Async。
 * ================================================================ */
uint32_t UART_CMD_Send(uint8_t *p_data, uint32_t length)
{
    fsp_err_t err;

    /* 等待上一次发送完成, 超时 ~100ms */
    uint32_t timeout = 100000;
    while (g_tx_active && --timeout) {
        ;
    }
    if (timeout == 0) {
        return 0;  /* 超时 */
    }

    g_tx_active = true;
    err = R_SCI_B_UART_Write(&g_uart4_ctrl, p_data, length);
    if (FSP_SUCCESS != err) {
        g_tx_active = false;
        return 0;
    }
    return length;
}

/* ================================================================
 *  UART_CMD_Send_Async — 异步发送 (字节入 tx_queue, TX ISR 消费)
 *
 *  ★ 临界区保护 kick-start 逻辑 (见 MIGRATION_PLAN 13.5 节)
 * ================================================================ */
void UART_CMD_Send_Async(uint8_t *p_data, uint32_t length)
{
    if (length == 0) return;

    taskENTER_CRITICAL();
    bool need_kick = !g_tx_active;
    if (need_kick) {
        g_tx_active = true;          /* 抢先占坑, 防止竞态 */
    }
    taskEXIT_CRITICAL();

    if (need_kick) {
        /* TX 空闲: 首字节直接写硬件启动 TX 链, 其余入队列 */
        R_SCI_B_UART_Write(&g_uart4_ctrl, &p_data[0], 1);
        for (uint32_t i = 1; i < length; i++) {
            xQueueSend(g_tx_queue, &p_data[i], portMAX_DELAY);
        }
    } else {
        /* TX 忙碌: 全部入队列, TX ISR 会逐个消费 */
        for (uint32_t i = 0; i < length; i++) {
            xQueueSend(g_tx_queue, &p_data[i], portMAX_DELAY);
        }
    }
}

/* ================================================================
 *  UART_CMD_SendStr — 异步发送字符串
 * ================================================================ */
void UART_CMD_SendStr(const char *str)
{
    UART_CMD_Send_Async((uint8_t *)str, (uint32_t)strlen(str));
}

/* ================================================================
 *  UART_CMD_Recv — 非阻塞读取
 * ================================================================ */
uint32_t UART_CMD_Recv(uint8_t *p_data, uint32_t length)
{
    uint32_t count = 0;

    while (count < length && g_rx_head != g_rx_tail) {
        p_data[count++] = g_rx_buf[g_rx_tail];
        g_rx_tail = (g_rx_tail + 1) & (RX_BUF_SIZE - 1);
    }

    return count;
}

/* ================================================================
 *  Servo_CMD_Parse — $ARM 帧协议解析
 *
 *  状态机逐字节解析，从环形缓冲区消费数据。
 *  与原裸机版本完全一致。
 * ================================================================ */

/* 解析器状态 */
typedef enum {
    STATE_IDLE = 0,       /* 等待 '$' */
    STATE_PREFIX,         /* 匹配 "ARM," */
    STATE_ANGLE,          /* 解析角度数值 */
    STATE_DONE             /* 帧结束 */
} parse_state_t;

int Servo_CMD_Parse(uint16_t angles_out[ARM_AXIS_COUNT])
{
    static parse_state_t s_state       = STATE_IDLE;
    static uint8_t      s_prefix_pos   = 0;
    static uint8_t      s_axis_idx     = 0;
    static uint16_t     s_angle_acc    = 0;
    static uint8_t      s_has_digit    = 0;
    static int8_t       s_negative     = 0;   /* 上位机坐标系: 负号标志 */

    uint8_t ch;

    while (rx_buf_read(&ch))
    {
        switch (s_state)
        {
        /* ---- 等待帧起始 '$' ---- */
        case STATE_IDLE:
            if (ch == '$') {
                s_state       = STATE_PREFIX;
                s_prefix_pos  = 0;
                s_axis_idx    = 0;
                s_angle_acc   = 0;
                s_has_digit   = 0;
                s_negative    = 0;
            } else {
                /* 非 '$' 字符放回缓冲区，留给回显处理 */
                rx_buf_unread();
                return SERVO_PARSE_NONE;
            }
            break;

        /* ---- 匹配前缀 "ARM," ---- */
        case STATE_PREFIX:
        {
            static const char prefix[] = "ARM,";
            if (ch == prefix[s_prefix_pos]) {
                s_prefix_pos++;
                if (s_prefix_pos >= 4) {
                    s_state = STATE_ANGLE;
                }
            } else if (ch == '$') {
                s_prefix_pos = 0;
            } else {
                s_state = STATE_IDLE;
            }
            break;
        }

        /* ---- 解析角度数值 ---- */
        case STATE_ANGLE:
            if (ch == '-' && !s_has_digit) {
                /* 上位机坐标系: 负号表示向前 */
                s_negative = 1;
            }
            else if (ch >= '0' && ch <= '9') {
                s_angle_acc = s_angle_acc * 10 + (uint16_t)(ch - '0');
                s_has_digit = 1;
                if (s_angle_acc > 999) s_angle_acc = 999;
            }
            else if (ch == ',' || ch == '\r' || ch == '\n') {
                if (s_has_digit && s_axis_idx < ARM_AXIS_COUNT) {
                    /* 上位机坐标系 → 舵机坐标系: servo = home_offset + dir × host_angle */
                    int16_t host_angle = (int16_t)s_angle_acc;
                    if (s_negative) host_angle = -host_angle;
                    int16_t servo_angle = (int16_t)g_sg90_arm_home_offset[s_axis_idx]
                                        + (int16_t)g_sg90_arm_dir[s_axis_idx] * host_angle;
                    if (servo_angle < 0)   servo_angle = 0;
                    if (servo_angle > 180) servo_angle = 180;
                    angles_out[s_axis_idx] = (uint16_t)servo_angle;
                    s_axis_idx++;
                }

                s_angle_acc = 0;
                s_has_digit = 0;
                s_negative  = 0;

                if (ch == '\r' || ch == '\n') {
                    if (s_axis_idx == ARM_AXIS_COUNT) {
                        s_state = STATE_IDLE;
                        return SERVO_PARSE_OK;
                    } else {
                        s_state = STATE_IDLE;
                        return SERVO_PARSE_ERR;
                    }
                }
            }
            else if (ch == ' ' || ch == '\t') {
                /* 跳过空白 */
            }
            else if (ch == '$') {
                s_state       = STATE_PREFIX;
                s_prefix_pos  = 0;
                s_axis_idx    = 0;
                s_angle_acc   = 0;
                s_has_digit   = 0;
                s_negative    = 0;
            }
            else {
                s_state = STATE_IDLE;
            }
            break;

        default:
            s_state = STATE_IDLE;
            break;
        }
    }

    return SERVO_PARSE_NONE;
}

/* ================================================================
 *  Car_CMD_Parse — $CAR 帧协议解析
 *
 *  帧格式: $CAR,<CMD>,<SPEED>\r\n
 *   CMD:    FORWARD / BACKWARD / LEFT / RIGHT
 *           ROTATE_LEFT / ROTATE_RIGHT / STOP
 *   SPEED:  0~100 (百分比)
 *
 *  例: $CAR,FORWARD,60\r\n
 *      $CAR,STOP,0\r\n
 *
 *  返回: CAR_PARSE_OK/ERR/NONE
 * ================================================================ */

/* 匹配命令字符串 */
static int car_match_cmd(const char *buf, uint8_t len)
{
    /* 按长度和内容匹配, 减少 strncmp 开销 */
    if (len == 7) {
        if (buf[0]=='F' && buf[1]=='O' && buf[2]=='R' && buf[3]=='W'
            && buf[4]=='A' && buf[5]=='R' && buf[6]=='D')  return 0;  /* FORWARD */
    }
    else if (len == 8) {
        if (buf[0]=='B' && buf[1]=='A' && buf[2]=='C' && buf[3]=='K'
            && buf[4]=='W' && buf[5]=='A' && buf[6]=='R' && buf[7]=='D')
                                                           return 1;  /* BACKWARD */
    }
    else if (len == 4) {
        if (buf[0]=='L' && buf[1]=='E' && buf[2]=='F' && buf[3]=='T')
                                                           return 2;  /* LEFT */
        if (buf[0]=='S' && buf[1]=='T' && buf[2]=='O' && buf[3]=='P')
                                                           return 6;  /* STOP */
    }
    else if (len == 5) {
        if (buf[0]=='R' && buf[1]=='I' && buf[2]=='G' && buf[3]=='H'
            && buf[4]=='T')                                return 3;  /* RIGHT */
    }
    else if (len == 11) {
        if (buf[0]=='R' && buf[1]=='O' && buf[2]=='T' && buf[3]=='A'
            && buf[4]=='T' && buf[5]=='E' && buf[6]=='_' && buf[7]=='L'
            && buf[8]=='E' && buf[9]=='F' && buf[10]=='T') return 4;  /* ROTATE_LEFT */
    }
    else if (len == 12) {
        if (buf[0]=='R' && buf[1]=='O' && buf[2]=='T' && buf[3]=='A'
            && buf[4]=='T' && buf[5]=='E' && buf[6]=='_' && buf[7]=='R'
            && buf[8]=='I' && buf[9]=='G' && buf[10]=='H'
            && buf[11]=='T')                               return 5;  /* ROTATE_RIGHT */
    }
    return -1;  /* 未知命令 */
}

int Car_CMD_Parse(uint8_t *cmd_out, uint8_t *speed_out)
{
    typedef enum {
        CAR_IDLE = 0,
        CAR_PREFIX,      /* 匹配 "CAR," */
        CAR_CMD,         /* 读取命令字符串 */
        CAR_SPEED,       /* 读取速度数值 */
    } car_state_t;

    static car_state_t s_state     = CAR_IDLE;
    static uint8_t     s_pref_pos  = 0;
    static char        s_cmd_buf[16];
    static uint8_t     s_cmd_len   = 0;
    static uint16_t    s_speed_acc = 0;

    uint8_t ch;

    while (rx_buf_read(&ch))
    {
        switch (s_state)
        {
        case CAR_IDLE:
            if (ch == '$') {
                s_state     = CAR_PREFIX;
                s_pref_pos  = 0;
                s_cmd_len   = 0;
                s_speed_acc = 0;
            } else {
                rx_buf_unread();
                return CAR_PARSE_NONE;
            }
            break;

        case CAR_PREFIX:
        {
            static const char prefix[] = "CAR,";
            if (ch == prefix[s_pref_pos]) {
                s_pref_pos++;
                if (s_pref_pos >= 4) {
                    s_state = CAR_CMD;
                }
            } else if (ch == '$') {
                s_pref_pos = 0;
            } else {
                s_state = CAR_IDLE;
            }
            break;
        }

        case CAR_CMD:
            if (ch == ',') {
                /* 命令结束, 匹配 */
                int match = car_match_cmd(s_cmd_buf, s_cmd_len);
                if (match < 0) {
                    s_state = CAR_IDLE;
                    return CAR_PARSE_ERR;
                }
                *cmd_out = (uint8_t)match;
                s_state = CAR_SPEED;
            }
            else if (s_cmd_len < sizeof(s_cmd_buf) - 1) {
                s_cmd_buf[s_cmd_len++] = (char)ch;
            }
            else {
                s_state = CAR_IDLE;
                return CAR_PARSE_ERR;
            }
            break;

        case CAR_SPEED:
            if (ch >= '0' && ch <= '9') {
                s_speed_acc = s_speed_acc * 10 + (uint16_t)(ch - '0');
                if (s_speed_acc > 100) s_speed_acc = 100;
            }
            else if (ch == '\r' || ch == '\n') {
                *speed_out = (uint8_t)s_speed_acc;
                s_state = CAR_IDLE;
                return CAR_PARSE_OK;
            }
            else if (ch == ' ' || ch == '\t') {
                /* 跳过空白 */
            }
            else if (ch == '$') {
                s_state     = CAR_PREFIX;
                s_pref_pos  = 0;
                s_cmd_len   = 0;
                s_speed_acc = 0;
            }
            else {
                s_state = CAR_IDLE;
                return CAR_PARSE_ERR;
            }
            break;

        default:
            s_state = CAR_IDLE;
            break;
        }
    }

    return CAR_PARSE_NONE;
}
