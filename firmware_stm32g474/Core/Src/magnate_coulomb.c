/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_coulomb.c                     *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-051)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (Кулонометр А·г, Вт·г, SOH)*
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (ADC PB1=I_bat, PA0=U_bat)        *
 * ПРИЗНАЧЕННЯ: Замір ємності батареї до, під час і після       *
 *              поїздки з урахуванням рекуперації (<= 65 зн.).  *
 ****************************************************************/

#include "solar_magnate_bike.h"

#define BAT_NOMINAL_MAH    32000UL
static uint32_t rem_mah   = BAT_NOMINAL_MAH;
static uint32_t used_mah  = 0UL;
static uint32_t regen_mah = 0UL;
static uint64_t acc_mas   = 0ULL;

void Magnate_Battery_1ms_Tick(int32_t i_bat_ma, uint16_t v_mv) {
    (void)v_mv;
    if (i_bat_ma > 150) {
        acc_mas += (uint32_t)i_bat_ma;
        while (acc_mas >= 3600000ULL) {
            acc_mas -= 3600000ULL;
            used_mah++;
            if (rem_mah > 0UL) rem_mah--;
        }
    } else if (i_bat_ma < -200) {
        static uint64_t reg_mas = 0ULL;
        reg_mas += (uint32_t)(-i_bat_ma);
        while (reg_mas >= 3600000ULL) {
            reg_mas -= 3600000ULL;
            regen_mah++;
            rem_mah++;
        }
    }
}
