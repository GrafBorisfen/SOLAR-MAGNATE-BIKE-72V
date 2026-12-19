/****************************************************************
 * ФАЙЛ:        Core/Inc/solar_magnate_bike.h                   *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-016)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v5.0.0-PRO-DASH (16 LED TM1638 + MASTER ALARM)  *
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (LQFP64) + Votol EM-100 + QS 260  *
 * ПРИЗНАЧЕННЯ: Єдина шина стану g_sys, маски 8 верхніх + 8     *
 *              нижніх LED TM1638 (SEG10/SEG9) та автотести.    *
 ****************************************************************/

#ifndef SOLAR_MAGNATE_BIKE_H
#define SOLAR_MAGNATE_BIKE_H

#include "stm32g4xx_hal.h"
#include <stdint.h>

#define TELEMETRY_MAGIC_ID 0x5474U
#define MOTOR_POLE_PAIRS   28U
#define WHEEL_CIRCUM_MM    2035U

/* МАСКИ ВЕРХНЬОГО РЯДУ (8 КОЛЬОРОВИХ LED НА SEG10 TM1638) */
#define TOP_LED_HEARTBEAT  (1U << 0) /* LED1 Зелений: CPU живий */
#define TOP_LED_HALL_OK    (1U << 1) /* LED2 Фіолет.: Холли ОК  */
#define TOP_LED_FOC_RUN    (1U << 2) /* LED3 Блакит.: Тяга FOC  */
#define TOP_LED_FW_BOOST   (1U << 3) /* LED4 Жовтий: Слаб. поля */
#define TOP_LED_TCS_WHEEL  (1U << 4) /* LED5 Помаранч: TCS/Wheel*/
#define TOP_LED_COIL_DRY   (1U << 5) /* LED6 Синій: Сушка дощ   */
#define TOP_LED_REGEN_ABS  (1U << 6) /* LED7 Червон.: Реген/ABS */
#define TOP_LED_VOICE_WIFI (1U << 7) /* LED8 Білий: Голос/WiFi  */

/* МАСКИ НИЖНЬОГО РЯДУ (8 ШТАТНИХ LED НА SEG9 TM1638) */
#define BOT_LED_BAT_100    (1U << 0)
#define BOT_LED_BAT_80     (1U << 1)
#define BOT_LED_BAT_60     (1U << 2)
#define BOT_LED_BAT_40     (1U << 3)
#define BOT_LED_BAT_LOW    (1U << 4)
#define BOT_LED_CRUISE     (1U << 5)
#define BOT_LED_SPORT      (1U << 6)
#define BOT_LED_LOCKED     (1U << 7)

/* РЕЖИМИ ТЕСТУВАННЯ ТА НАЛАШТУВАННЯ */
typedef enum {
    MODE_NORMAL_RIDE   = 0U,
    TEST_1_BENCH_MX    = 1U, /* Первісне автокалібрування Холлів */
    TEST_2_FIELD_CHECK = 2U  /* Сервісний тест перед виїздом    */
} Magnate_RunMode_t;

typedef struct {
    uint8_t  unlocked;
    uint8_t  sport_mode;
    uint8_t  cruise_on;
    uint8_t  coil_dry_on;
    uint8_t  err_code;       /* 0 = ОК, 1..8 = Активна аварія   */
    uint8_t  err_ack;        /* 1 = Водій підтвердив помилку    */
    uint8_t  top_leds;       /* Маска верхніх 8 кольорових LED  */
    uint8_t  bot_leds;       /* Маска нижніх 8 штатних LED      */
    uint16_t wheel_rpm;
    uint16_t v_bat_mv;
    int32_t  i_bat_ma;
    int8_t   t_motor_c;
    int8_t   t_board_c;
    Magnate_RunMode_t run_mode;
} Magnate_SysState_t;

extern volatile Magnate_SysState_t g_sys;

void TM1638_Update_DualRow(uint8_t speed_kmh, uint8_t top_mask,
                           uint8_t bot_mask, uint8_t err_code);
uint8_t TM1638_Read_Keys(void);
void Magnate_Run_Bench_MX_Test(void);
void Magnate_Run_Field_Service_Test(void);

#endif /* SOLAR_MAGNATE_BIKE_H */

