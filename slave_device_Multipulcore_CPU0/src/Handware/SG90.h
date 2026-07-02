#ifndef __SG90_H
#define __SG90_H

#include "hw_instances.h"

#ifdef __cplusplus
extern "C"{
#endif

/*
 * ============================================================
 *  六轴机械臂舵机 PWM 驱动 — SG90 标准舵机 (RA8P1)
 * ============================================================
 *
 * 硬件映射（3 路 GPT × 2 通道 = 6 路 PWM，20ms / 50Hz）：
 *   GPT 通道  | 引脚  | 舵机号 | 机械臂功能
 *   Timer5-A  |  —   |   0   | BASE   — 底座旋转关节
 *   Timer5-B  |  —   |   1   | J1     — 肩部俯仰关节
 *   Timer6-A  |  —   |   2   | J2     — 肘部俯仰关节
 *   Timer6-B  |  —   |   3   | J3     — 腕部俯仰关节
 *   Timer9-A  |  —   |   4   | CAM_P  — 摄像头 Pan  水平（保留）
 *   Timer9-B  |  —   |   5   | CAM_T  — 摄像头 Tilt 垂直（保留）
 *
 *  说明：舵机 4/5 预留给后期摄像头云台，当前版本不控制。
 *
 * ============================================================
 *  SG90 标准时序（0°~180° → 0.5ms~2.5ms 脉宽）
 * ============================================================
 *     0°  → 0.5ms 脉宽（占空比  2.5%）
 *    90°  → 1.5ms 脉宽（占空比  7.5%）
 *   180°  → 2.5ms 脉宽（占空比 12.5%）
 *
 * 角度 → 占空比计数值 换算（纯整数数学，无浮点）：
 *   duty = period_counts × (90000 + angle × 2000) / 3,600,000
 *
 *   period_counts = 5,000,000（PCLK 250MHz / 20ms 周期）
 *   有效输出范围: 125,000 (0.5ms) ~ 625,000 (2.5ms)
 *
 * ============================================================
 *  与上位机 RZ/G2L 的通信协议
 * ============================================================
 *
 * 【上位机 → RA8P1】
 *   单组角度:  $ARM,<BASE>,<J1>,<J2>,<J3>\r\n
 *   例:        $ARM,90,45,30,120\r\n
 *             （BASE=90°  J1=45°  J2=30°  J3=120°）
 *
 *   多组轨迹: 连续发送多个 $ARM,... 帧，每帧一组 4 轴角度，
 *             RA8P1 按接收顺序实时执行。
 *
 *   BASE/J1/J2/J3 值范围: 0~180（超出自动钳位）
 *   舵机 4/5（摄像头云台）本版本不受 $ARM 指令控制。
 *
 * 【RA8P1 → 上位机】
 *   #OK\r\n       — 帧解析成功、舵机已更新
 *   #ERR\r\n      — 帧格式错误
 *   #RDY\r\n      — 系统上电初始化完成
 *
 * ============================================================
 */

/* ---- 舵机总数 ---- */
#define SG90_COUNT          6

/* ---- 机械臂舵机索引 ---- */
#define SG90_ARM_BASE       0    /* 底座旋转 */
#define SG90_ARM_J1         1    /* 肩部关节 */
#define SG90_ARM_J2         2    /* 肘部关节 */
#define SG90_ARM_J3         3    /* 腕部关节 */

/* ---- 机械臂舵机数量 ---- */
#define SG90_ARM_COUNT      4

/* ---- 机械臂各轴归位偏移量（上位机坐标系 0° 映射到此舵机角度） ----
 * 上位机发送 $ARM,0,0,0,0 时，BASE→30°, J1/J2/J3→90°
 * 即高位机角度 0 对应舵机归位位置，而非硬编码的 90° 中立点 */
#define SG90_HOME_BASE      150
#define SG90_HOME_J1        90
#define SG90_HOME_J2        90
#define SG90_HOME_J3        90
extern const uint16_t g_sg90_arm_home_offset[SG90_ARM_COUNT];

/* ---- 机械臂各轴方向符号（+1=正向, -1=反向, 上位机正角度对应舵机角度增减）
 * 变换公式: servo = home_offset[axis] + dir[axis] × host_angle */
extern const int8_t g_sg90_arm_dir[SG90_ARM_COUNT];

/* ---- 摄像头云台舵机索引 ---- */
#define SG90_CAM_PAN        4    /* 水平旋转（保留） */
#define SG90_CAM_TILT       5    /* 垂直俯仰（保留） */

/* ---- 角度范围 ---- */
#define SG90_ANGLE_MIN      0
#define SG90_ANGLE_MAX      180

/* ---- SG90 标准脉宽（微秒） ---- */
#define SG90_PULSE_MIN_US   500    /*  0° → 0.5ms */
#define SG90_PULSE_MID_US   1500   /* 90° → 1.5ms */
#define SG90_PULSE_MAX_US   2500   /* 180° → 2.5ms */

/* ---- PWM 周期（微秒） ---- */
#define SG90_PERIOD_US      20000  /* 20ms → 50Hz */

/* ---- 角度→占空比 整数换算宏 ----
 * 公式: duty = period × (90000 + angle × 2000) / 3,600,000
 * 使用 uint64_t 中间变量防止 32 位溢出
 */
#define SG90_ANGLE_TO_DUTY(period_counts, angle) \
    ((uint32_t)(((uint64_t)(period_counts) * (90000UL + (uint32_t)(angle) * 2000UL)) / 3600000UL))

/* ================================================================
 *  函数声明
 * ================================================================ */

/** 初始化全部 6 路舵机 PWM（3 路 GPT 打开/启动，默认角度=0°） */
void SG90_Init(void);

/** 设置单路舵机角度（servo_id: 0~5, angle: 0~180） */
void SG90_SetAngle(uint8_t servo_id, uint16_t angle);

/** 同步更新全部 6 路舵机角度（angles[6] 每路 0~180） */
void SG90_SetAllAngles(const uint16_t angles[SG90_COUNT]);

/** 渐变（斜坡）更新全部 6 路舵机角度。
 *  从当前角度出发，每 step_delay_ms 毫秒每路只走 step_deg 度，直到全部到达 target。
 *  @param target[6]    目标角度（每路 0~180）
 *  @param step_deg     每步角度增量（≥1，建议 1）
 *  @param step_delay_ms 每步间隔（建议 ≥20ms，即一个 PWM 周期）
 *  @note 用途：避免一次性大角度跳变。SG90 堵转电流约 0.6A/颗，6 颗同时跳变会产生
 *        3~4A 浪涌拉垮供电导致舵机掉电复位。渐变使每颗舵机每周期只做微小修正，
 *        平均电流大幅下降。 */
void SG90_SetAllAnglesRamp(const uint16_t target[SG90_COUNT], uint8_t step_deg, uint16_t step_delay_ms);

/** 顺序渐变（斜坡）更新全部 6 路舵机角度 —— 一次只动一颗。
 *  依次把第 0 路…第 5 路各自从当前角度渐变到 target，一路到位（停转、几乎不耗电）
 *  后再处理下一路。任意时刻只有 1 颗舵机在驱动，峰值电流≈单颗舵机（~0.6A），
 *  对弱供电最友好。适用于上电归位等大角度、供电余量不足的场合。
 *  @param target[6]     目标角度（每路 0~180）
 *  @param step_deg      每步角度增量（≥1，建议 1）
 *  @param step_delay_ms 每步间隔（建议 ≥20ms，即一个 PWM 周期）
 *  @note 比同步渐变慢（6 路串行），但电流最省。供电充足时可改用 SG90_SetAllAnglesRamp。 */
void SG90_SetAllAnglesRampSeq(const uint16_t target[SG90_COUNT], uint8_t step_deg, uint16_t step_delay_ms);

/** 设置机械臂 4 轴角度（BASE / J1 / J2 / J3，其余 2 路不变） */
void SG90_SetArmAngles(uint16_t base, uint16_t j1, uint16_t j2, uint16_t j3);

/** 设置摄像头云台 2 轴角度（CAM_PAN / CAM_TILT，其余 4 路不变）
 *  @note 当前版本保留接口，暂不参与 $ARM 帧解析 */
void SG90_SetCameraAngles(uint16_t pan, uint16_t tilt);

/** 读取单路当前角度 */
uint16_t SG90_GetAngle(uint8_t servo_id);

/** 读取全部 6 路当前角度到 angles[6] */
void SG90_GetAllAngles(uint16_t angles[SG90_COUNT]);

#ifdef __cplusplus
}
#endif

#endif
