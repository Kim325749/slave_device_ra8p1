#include "SG90.h"
#include "FreeRTOS.h"
#include "task.h"

/*
 * ============================================================
 *  六轴机械臂舵机 PWM 驱动 — SG90 标准舵机 (RA8P1)
 *
 *  硬件映射（3 路 GPT × 2 通道 = 6 路 PWM）：
 *   舵机 0 (BASE)  → Timer5 GTIOCA
 *   舵机 1 (J1)    → Timer5 GTIOCB
 *   舵机 2 (J2)    → Timer6 GTIOCA
 *   舵机 3 (J3)    → Timer6 GTIOCB
 *   舵机 4 (CAM_P) → Timer9 GTIOCA（摄像头，保留）
 *   舵机 5 (CAM_T) → Timer9 GTIOCB（摄像头，保留）
 *
 *  PWM 周期: 20ms (50Hz), 脉宽 0.5~2.5ms (0°~180°)
 *
 *  角度 → 占空比计数值（纯整数运算）:
 *    duty = period × (90000 + angle × 2000) / 3,600,000
 * ============================================================
 */

/* ---- 每路舵机对应的 GPT 控制块指针 ---- */
static const gpt_instance_ctrl_t * sg90_ctrl_list[SG90_COUNT] =
{
    &g_timer5_ctrl,  /* 0: BASE  */
    &g_timer5_ctrl,  /* 1: J1    */
    &g_timer6_ctrl,  /* 2: J2    */
    &g_timer6_ctrl,  /* 3: J3    */
    &g_timer9_ctrl,  /* 4: CAM_P */
    &g_timer9_ctrl   /* 5: CAM_T */
};

/* ---- 每路舵机对应的 GPT 输出引脚 ---- */
static const gpt_io_pin_t sg90_pin_list[SG90_COUNT] =
{
    GPT_IO_PIN_GTIOCA,  /* 0: Timer5 A */
    GPT_IO_PIN_GTIOCB,  /* 1: Timer5 B */
    GPT_IO_PIN_GTIOCA,  /* 2: Timer6 A */
    GPT_IO_PIN_GTIOCB,  /* 3: Timer6 B */
    GPT_IO_PIN_GTIOCA,  /* 4: Timer9 A */
    GPT_IO_PIN_GTIOCB   /* 5: Timer9 B */
};

/* ---- 3 路 GPT 周期计数值 ---- */
static uint32_t g_period_buf[3] = {0};
/* 索引: timer5=0, timer6=1, timer9=2 */

/* ---- 6 轴当前角度缓存（用于查询回传） ---- */
static uint16_t g_current_angles[SG90_COUNT] = {0};

/* ---- 机械臂各轴归位偏移量: 上位机坐标 0° → 舵机实际角度 ---- */
const uint16_t g_sg90_arm_home_offset[SG90_ARM_COUNT] = {
    SG90_HOME_BASE, SG90_HOME_J1, SG90_HOME_J2, SG90_HOME_J3
};

/* ---- 机械臂各轴方向符号: +1=正向, -1=反向 ---- */
const int8_t g_sg90_arm_dir[SG90_ARM_COUNT] = {
    -1,  /* BASE: 反向 (对调正负) */
    1,   /* J1:   正向 */
    -1,  /* J2:   反向 (对调正负) */
    1    /* J3:   正向 */
};

/* ---- 内部：舵机号 → 定时器索引 ---- */
static uint8_t GetTimerIndex(uint8_t servo_id)
{
    if (servo_id <= 1)      return 0;   /* Timer5 */
    else if (servo_id <= 3) return 1;   /* Timer6 */
    else                    return 2;   /* Timer9 */
}

/* ================================================================
 *  SG90_Init — 初始化 6 路舵机 PWM
 * ================================================================ */
void SG90_Init(void)
{
    timer_info_t info;

    /* 1. 打开 3 路 GPT */
    R_GPT_Open(&g_timer5_ctrl, &g_timer5_cfg);
    R_GPT_Open(&g_timer6_ctrl, &g_timer6_cfg);
    R_GPT_Open(&g_timer9_ctrl, &g_timer9_cfg);

    /* 2. 读取每路 GPT 周期计数值 */
    R_GPT_InfoGet(&g_timer5_ctrl, &info);
    g_period_buf[0] = info.period_counts;

    R_GPT_InfoGet(&g_timer6_ctrl, &info);
    g_period_buf[1] = info.period_counts;

    R_GPT_InfoGet(&g_timer9_ctrl, &info);
    g_period_buf[2] = info.period_counts;

    /* 3. 全部舵机初始姿态设为 90°（中立/上电姿态，1.5ms 脉宽）。
     *    注意：先设好占空比再启动定时器，启动后舵机即朝 90° 运动。 */
    for (uint8_t i = 0; i < SG90_COUNT; i++)
    {
        uint8_t  t_idx   = GetTimerIndex(i);
        uint32_t duty_90 = SG90_ANGLE_TO_DUTY(g_period_buf[t_idx], 90);
        R_GPT_DutyCycleSet(sg90_ctrl_list[i], duty_90, sg90_pin_list[i]);
        g_current_angles[i] = 90;
    }

    /* 4. 分时启动 3 路 GPT：每启动一路，让其对应的 2 颗舵机先到达 90° 并停转卸载，
     *    再启动下一路。避免上电瞬间 6 颗舵机同时动作产生 3~4A 浪涌拉垮供电。 */
    R_GPT_Start(&g_timer5_ctrl);   /* BASE + J1 先动 */
    vTaskDelay(pdMS_TO_TICKS(800));
    R_GPT_Start(&g_timer6_ctrl);   /* J2 + J3 */
    vTaskDelay(pdMS_TO_TICKS(800));
    R_GPT_Start(&g_timer9_ctrl);   /* 摄像头 2 路 */
    vTaskDelay(pdMS_TO_TICKS(800));
}

/* ================================================================
 *  SG90_SetAngle — 单路角度设定
 *    servo_id: 0~5
 *    angle:    0~180°
 *
 *  换算: duty = period × (90000 + angle × 2000) / 3,600,000
 * ================================================================ */
void SG90_SetAngle(uint8_t servo_id, uint16_t angle)
{
    if (servo_id >= SG90_COUNT)  return;
    if (angle > SG90_ANGLE_MAX)  angle = SG90_ANGLE_MAX;

    uint8_t  t_idx    = GetTimerIndex(servo_id);
    uint32_t duty_cnt = SG90_ANGLE_TO_DUTY(g_period_buf[t_idx], angle);

    R_GPT_DutyCycleSet(sg90_ctrl_list[servo_id], duty_cnt, sg90_pin_list[servo_id]);
    g_current_angles[servo_id] = angle;
}

/* ================================================================
 *  SG90_SetAllAngles — 同步更新全部 6 路
 *    angles[6]: 每路 0~180°
 *
 *  6 路 DutyCycleSet 在同一个 20ms 周期内连续写入，
 *  下一周期边界时 GPT 影子寄存器同步加载，实现 6 轴联动。
 * ================================================================ */
void SG90_SetAllAngles(const uint16_t angles[SG90_COUNT])
{
    for (uint8_t i = 0; i < SG90_COUNT; i++)
    {
        uint16_t angle = angles[i];
        if (angle > SG90_ANGLE_MAX)  angle = SG90_ANGLE_MAX;

        uint8_t  t_idx    = GetTimerIndex(i);
        uint32_t duty_cnt = SG90_ANGLE_TO_DUTY(g_period_buf[t_idx], angle);

        R_GPT_DutyCycleSet(sg90_ctrl_list[i], duty_cnt, sg90_pin_list[i]);
        g_current_angles[i] = angle;
    }
}

/* ================================================================
 *  SG90_SetAllAnglesRamp — 渐变（斜坡）更新全部 6 路
 *    target[6]:       每路目标角度 0~180°
 *    step_deg:        每步角度增量（≥1）
 *    step_delay_ms:   每步间隔（建议 ≥20ms，一个 PWM 周期）
 *
 *  从各路当前角度出发，每个时间步把所有路朝目标推进 step_deg 度，
 *  直到全部到位。6 路同步渐变，但每路每步只动 step_deg 度，
 *  避免一次性大角度跳变产生堵转浪涌拉垮舵机供电。
 * ================================================================ */
void SG90_SetAllAnglesRamp(const uint16_t target[SG90_COUNT], uint8_t step_deg, uint16_t step_delay_ms)
{
    if (step_deg == 0) step_deg = 1;

    bool moving;
    do
    {
        moving = false;
        for (uint8_t i = 0; i < SG90_COUNT; i++)
        {
            uint16_t t = target[i];
            if (t > SG90_ANGLE_MAX) t = SG90_ANGLE_MAX;

            int32_t cur  = (int32_t)g_current_angles[i];
            int32_t diff = (int32_t)t - cur;

            if (diff != 0)
            {
                moving = true;
                int32_t next = (diff > 0) ? (cur + (int32_t)step_deg)
                                          : (cur - (int32_t)step_deg);
                /* 钳位到目标，避免越过 */
                if (diff > 0 && next > (int32_t)t) next = (int32_t)t;
                if (diff < 0 && next < (int32_t)t) next = (int32_t)t;

                SG90_SetAngle(i, (uint16_t)next);
            }
        }

        if (moving)
        {
            vTaskDelay(pdMS_TO_TICKS(step_delay_ms));
        }
    } while (moving);
}

/* ================================================================
 *  SG90_SetAllAnglesRampSeq — 顺序渐变（一次只动一颗）
 *    target[6]:       每路目标角度 0~180°
 *    step_deg:        每步角度增量（≥1）
 *    step_delay_ms:   每步间隔（建议 ≥20ms，一个 PWM 周期）
 *
 *  依次把每一路从当前角度渐变到 target，一路到位后再处理下一路。
 *  到位的舵机停转、几乎不耗电，所以任意时刻只有 1 颗舵机在驱动，
 *  峰值电流≈单颗舵机。对弱供电最友好，是上电归位的首选方式。
 * ================================================================ */
void SG90_SetAllAnglesRampSeq(const uint16_t target[SG90_COUNT], uint8_t step_deg, uint16_t step_delay_ms)
{
    if (step_deg == 0) step_deg = 1;

    for (uint8_t i = 0; i < SG90_COUNT; i++)
    {
        uint16_t t = target[i];
        if (t > SG90_ANGLE_MAX) t = SG90_ANGLE_MAX;

        /* 把第 i 路从当前角度渐变到 target[i] */
        while (g_current_angles[i] != t)
        {
            int32_t cur  = (int32_t)g_current_angles[i];
            int32_t diff = (int32_t)t - cur;
            int32_t next = (diff > 0) ? (cur + (int32_t)step_deg)
                                      : (cur - (int32_t)step_deg);
            if (diff > 0 && next > (int32_t)t) next = (int32_t)t;
            if (diff < 0 && next < (int32_t)t) next = (int32_t)t;

            SG90_SetAngle(i, (uint16_t)next);
            vTaskDelay(pdMS_TO_TICKS(step_delay_ms));
        }

        /* 该路到位后再停一小段，让它彻底卸载驱动电流，再处理下一路 */
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

/* ================================================================
 *  SG90_SetArmAngles — 设置机械臂 4 轴（BASE/J1/J2/J3）
 *    base/j1/j2/j3: 0~180°
 *
 *  其余 2 路（摄像头云台）角度保持不变。
 *  这是上位机 $ARM 帧的主要执行入口。
 * ================================================================ */
void SG90_SetArmAngles(uint16_t base, uint16_t j1, uint16_t j2, uint16_t j3)
{
    uint16_t angles[SG90_COUNT];

    /* 机械臂 4 轴使用上位机下发值 */
    angles[SG90_ARM_BASE] = base;
    angles[SG90_ARM_J1]   = j1;
    angles[SG90_ARM_J2]   = j2;
    angles[SG90_ARM_J3]   = j3;

    /* 摄像头 2 轴保持原值不变 */
    angles[SG90_CAM_PAN]  = g_current_angles[SG90_CAM_PAN];
    angles[SG90_CAM_TILT] = g_current_angles[SG90_CAM_TILT];

    /* ★ 逐轴顺序渐变: 一次只动一路, 1°/步, 25ms/步 (慢速平稳) */
    SG90_SetAllAnglesRampSeq(angles, 1, 25);
}

/* ================================================================
 *  SG90_SetCameraAngles — 设置摄像头 2 轴（保留接口）
 *    pan:  水平角度 0~180°
 *    tilt: 垂直角度 0~180°
 *
 *  后期摄像头云台控制时启用。
 * ================================================================ */
void SG90_SetCameraAngles(uint16_t pan, uint16_t tilt)
{
    SG90_SetAngle(SG90_CAM_PAN,  pan);
    SG90_SetAngle(SG90_CAM_TILT, tilt);
}

/* ================================================================
 *  SG90_GetAngle — 读取单路当前角度
 * ================================================================ */
uint16_t SG90_GetAngle(uint8_t servo_id)
{
    if (servo_id >= SG90_COUNT)  return 0;
    return g_current_angles[servo_id];
}

/* ================================================================
 *  SG90_GetAllAngles — 读取全部 6 路当前角度
 * ================================================================ */
void SG90_GetAllAngles(uint16_t angles[SG90_COUNT])
{
    for (uint8_t i = 0; i < SG90_COUNT; i++)
    {
        angles[i] = g_current_angles[i];
    }
}
