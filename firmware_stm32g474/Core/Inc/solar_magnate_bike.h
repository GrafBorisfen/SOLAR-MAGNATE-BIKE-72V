/****************************************************************
 * ФАЙЛ:        Core/Inc/solar_magnate_bike.h                   *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-055)            *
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