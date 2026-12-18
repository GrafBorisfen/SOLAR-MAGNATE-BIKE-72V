import os

r = os.path.join(os.path.expanduser("~"), "Desktop", "SOLAR-MAGNATE-BIKE-72V")

files = {
    r"firmware_stm32g474\Core\Inc\solar_magnate_bike.h": """/****************************************************************
 * ФАЙЛ:        Core/Inc/solar_magnate_bike.h                   *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-049)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (Головний заголовок)       *
 * СПІВДРУЖНІСТЬ: Козак =GrafBorisfen= & AI Engineering Council  *
 * ПРИСТРІЙ:    STM32G474RET6 (LQFP64) + Votol EM-100 + QS 260  *
 * ПРИЗНАЧЕННЯ: Константи 28PP, структура телеметрії 0x5474,    *
 *              прототипи FOC, кулонометра, звуку та TM1638.    *
 ****************************************************************/

#ifndef SOLAR_MAGNATE_BIKE_H
#define SOLAR_MAGNATE_BIKE_H

#include "stm32g4xx_hal.h"
#include <stdint.h>

#define TELEMETRY_MAGIC_ID 0x5474U  /* Маркер кадру SM-474      */
#define MOTOR_POLE_PAIRS   28U      /* 28 пар полюсів (56 магн.)*/
#define WHEEL_CIRCUM_MM    2035U    /* Колесо 120/90-17 (мм)    */
#define I_PHASE_MAX_MA     130000   /* Піковий фазний струм 130А*/
#define I_REGEN_MAX_MA     -35000   /* Рекуперація в АКБ до 35А */

typedef struct __attribute__((packed)) {
    uint16_t magic;          /* Маркер кадру 0x5474           */
    uint16_t v_bat_mv;       /* Напруга батареї (мВ)          */
    int32_t  i_bat_ma;       /* Струм АКБ (+розряд / -реген)  */
    uint16_t rpm_wheel;      /* Оберти колеса (об/хв)         */
    int8_t   t_motor_c;      /* Температура QS 260 (°C)       */
    int8_t   t_board_c;      /* Температура ключів (°C)       */
    uint16_t rem_mah;        /* Залишок ємності АКБ (мА·год)  */
    uint16_t used_mah;       /* Витрачено за поїздку (мА·год) */
    uint16_t regen_mah;      /* Повернуто рекуперацією (мАг)  */
    uint16_t used_wh;        /* Витрачено енергії (Вт·год)    */
    uint8_t  soh_pct;        /* Здоров'я батареї SOH (%)      */
    uint8_t  est_range_km;   /* Прогноз запасу ходу (км)      */
    uint16_t t_0_60_ms;      /* Час розгону 0-60 км/год (мс)  */
    uint16_t t_0_100_ms;     /* Час розгону 0-100 км/год (мс) */
    int8_t   pitch_deg;      /* Кут підйому вилки (MPU6050)   */
    uint8_t  err_code;       /* Код помилки (0 = ОК, 1..8)    */
    uint32_t odo_m;          /* Повний одометр (у метрах)     */
} Magnate_Telemetry_t;

void Magnate_FOC_25kHz_Step(int16_t ia_raw, int16_t ib_raw);
void Magnate_Hall_EXTI_Update(void);
void Magnate_Battery_1ms_Tick(int32_t i_bat_ma, uint16_t v_mv);
void Magnate_Voice_Push(uint8_t clip_id);
void Magnate_Send_Telemetry(const Magnate_Telemetry_t *pkt);

#endif /* SOLAR_MAGNATE_BIKE_H */
""",
    r"firmware_stm32g474\Core\Src\magnate_foc_core.c": """/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_foc_core.c                    *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-049)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (FOC + CORDIC + Просушка)  *
 * СПІВДРУЖНІСТЬ: Козак =GrafBorisfen= & AI Engineering Council  *
 * ПРИСТРІЙ:    STM32G474RET6 (TIM1 + TIM2 + CORDIC + DAC1)     *
 * ПРИЗНАЧЕННЯ: Прямий і зворотний Парк на CORDIC (25 кГц),     *
 *              розрахунок RPM по TIM2 (1 мкс) та просушка      *
 *              обмоток Id-струмом після дощу (Static Coil Dry).*
 ****************************************************************/

#include "solar_magnate_bike.h"

volatile uint16_t g_elec_angle_q16 = 0U;
volatile uint16_t g_wheel_rpm      = 0U;
volatile int16_t  g_wheel_accel    = 0;
volatile uint8_t  g_bike_unlocked  = 0U;
volatile uint8_t  g_coil_dry_mode  = 0U;
volatile int32_t  g_target_iq_ma   = 0;

static const uint16_t hall_angle_lut[8] = {
    0U, 0U, 21845U, 10922U, 43690U, 54613U, 32768U, 0U
};
static uint32_t last_hall_us = 0U;
static uint16_t prev_rpm     = 0U;

void Magnate_Hall_EXTI_Update(void) {
    uint8_t h = (uint8_t)(GPIOC->IDR & 0x07U);
    if (h >= 1U && h <= 6U) {
        g_elec_angle_q16 = hall_angle_lut[h];
    }
    uint32_t now_us = TIM2->CNT;
    uint32_t dt_us  = now_us - last_hall_us;
    last_hall_us    = now_us;
    if (dt_us > 250U && dt_us < 500000U) {
        uint16_t rpm_now = (uint16_t)(357143UL / dt_us);
        g_wheel_accel = (int16_t)rpm_now - (int16_t)prev_rpm;
        prev_rpm      = rpm_now;
        g_wheel_rpm   = rpm_now;
    }
}

void Magnate_FOC_25kHz_Step(int16_t ia_raw, int16_t ib_raw) {
    if (!g_bike_unlocked && !g_coil_dry_mode) {
        TIM1->CCR1 = 1700U;
        TIM1->CCR2 = 1700U;
        TIM1->CCR3 = 1700U;
        return;
    }
    int32_t alpha = ia_raw;
    int32_t beta  = (((int32_t)ia_raw + 2 * (int32_t)ib_raw) *
                     18919) >> 15;

    CORDIC->CSR = (1U << CORDIC_CSR_FUNC_Pos) |
                  (6U << CORDIC_CSR_PRECISION_Pos) |
                  CORDIC_CSR_NARGS | CORDIC_CSR_NRES;
    CORDIC->WDATA = ((uint32_t)(uint16_t)beta << 16) |
                    (uint16_t)alpha;
    CORDIC->WDATA = (uint32_t)(uint16_t)(-g_elec_angle_q16) << 16;

    uint32_t res_dq = CORDIC->RDATA;
    int16_t id = (int16_t)(res_dq & 0xFFFFU);
    int16_t iq = (int16_t)(res_dq >> 16);
    (void)CORDIC->RDATA;

    int16_t id_ref = (g_coil_dry_mode && g_wheel_rpm == 0U) ?
                     450 : 0;
    int16_t iq_ref = (g_coil_dry_mode) ?
                     0 : (int16_t)(g_target_iq_ma >> 6);

    int16_t vd = (int16_t)((id_ref - id) >> 2);
    int16_t vq = (int16_t)((iq_ref - iq) >> 1);
    if (vd > 1400) vd = 1400; else if (vd < -1400) vd = -1400;
    if (vq > 1400) vq = 1400; else if (vq < -1400) vq = -1400;

    CORDIC->WDATA = ((uint32_t)(uint16_t)vq << 16) |
                    (uint16_t)vd;
    CORDIC->WDATA = (uint32_t)g_elec_angle_q16 << 16;

    uint32_t res_ab = CORDIC->RDATA;
    int16_t va = (int16_t)(res_ab & 0xFFFFU);
    int16_t vb = (int16_t)(res_ab >> 16);
    (void)CORDIC->RDATA;

    int32_t u_a = 1700 + va;
    int32_t u_b = 1700 - (va >> 1) + ((vb * 28377) >> 15);
    int32_t u_c = 1700 - (va >> 1) - ((vb * 28377) >> 15);

    TIM1->CCR1 = (uint16_t)((u_a < 100) ? 100 :
                 (u_a > 3300 ? 3300 : u_a));
    TIM1->CCR2 = (uint16_t)((u_b < 100) ? 100 :
                 (u_b > 3300 ? 3300 : u_b));
    TIM1->CCR3 = (uint16_t)((u_c < 100) ? 100 :
                 (u_c > 3300 ? 3300 : u_c));
}
"""
}

for rel, content in files.items():
    p = os.path.join(r, rel)
    with open(p, "w", encoding="utf-8") as f:
        f.write(content)
print("CREATED:", len(files))
