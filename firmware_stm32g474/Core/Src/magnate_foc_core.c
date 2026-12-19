/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_foc_core.c                    *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-051)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (FOC + CORDIC + Просушка)  *
 *              Козак =GrafBorisfen=                            *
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

/****************************************************************
 * ДОДАТОК ДО:  Core/Src/magnate_foc_core.c                     *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-016)            *
 * ПРИЗНАЧЕННЯ: Тест №1 (первісне налаштування з CubeMX) та     *
 *              Тест №2 (експрес-перевірка перед виїздом).      *
 ****************************************************************/

volatile Magnate_SysState_t g_sys = {0};
volatile uint16_t g_calib_hall_offset = 0U;
volatile uint8_t  g_test_result_pct   = 0U;

/* ПРОГРАМА А: Первісне автокалібрування на стенді з CubeMX */
void Magnate_Run_Bench_MX_Test(void) {
    g_sys.run_mode = TEST_1_BENCH_MX;
    /* 1. Біжучий вогонь по всіх 16 LED TM1638 + MASTER ALARM */
    for (uint8_t i = 0U; i < 8U; i++) {
        TM1638_Update_DualRow(88U, (uint8_t)(1U << i),
                              (uint8_t)(1U << i), 1U);
        HAL_Delay(120U);
    }
    /* 2. Плавне відкрите обертання для фіксації кута Холлів */
    g_sys.coil_dry_on = 1U;
    HAL_Delay(1500U);
    g_calib_hall_offset = (uint16_t)(GPIOC->IDR & 0x07U);
    g_sys.coil_dry_on = 0U;
    g_sys.run_mode = MODE_NORMAL_RIDE;
}

/* ПРОГРАМА Б: Експрес-тест перед виїздом за бажанням водія */
void Magnate_Run_Field_Service_Test(void) {
    g_sys.run_mode = TEST_2_FIELD_CHECK;
    uint8_t score = 100U;
    uint8_t h = (uint8_t)(GPIOC->IDR & 0x07U);
    if (h == 0U || h == 7U) { g_sys.err_code = 1U; score -= 30U; }
    if (g_sys.v_bat_mv < 60000U) { g_sys.err_code = 6U; score -= 30U; }
    if (g_sys.t_motor_c > 90) { g_sys.err_code = 3U; score -= 20U; }
    g_test_result_pct = score;
    g_sys.run_mode = MODE_NORMAL_RIDE;
}
