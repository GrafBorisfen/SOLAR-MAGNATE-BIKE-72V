/****************************************************************
 * ФАЙЛ:        Core/Src/tm1638_dash.c                         *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-016)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v5.0.0-PRO-DASH (Верхні 8 LED SEG10 + Нижні 8)  *
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (PC10..12 TM1638, PC7 ALARM LED)  *
 * ПРИЗНАЧЕННЯ: Керування 8 верхніми кольоровими LED (біт 0x02) *
 *              і 8 нижніми LED (біт 0x01) по штатних 3 дротах  *
 *              + мигання великого червоного LED на PC7.        *
 ****************************************************************/

#include "solar_magnate_bike.h"

#define TM_STB_H()   (GPIOC->BSRR = GPIO_BSRR_BS10)
#define TM_STB_L()   (GPIOC->BSRR = GPIO_BSRR_BR10)
#define TM_CLK_H()   (GPIOC->BSRR = GPIO_BSRR_BS11)
#define TM_CLK_L()   (GPIOC->BSRR = GPIO_BSRR_BR11)
#define TM_DIO_H()   (GPIOC->BSRR = GPIO_BSRR_BS12)
#define TM_DIO_L()   (GPIOC->BSRR = GPIO_BSRR_BR12)

/* Великий мигаючий червоний індикатор помилок на PC7 */
#define ALARM_LED_ON()   (GPIOC->BSRR = GPIO_BSRR_BS7)
#define ALARM_LED_OFF()  (GPIOC->BSRR = GPIO_BSRR_BR7)

static const uint8_t seg7_digits[10] = {
    0x3FU, 0x06U, 0x5BU, 0x4FU, 0x66U,
    0x6DU, 0x7DU, 0x07U, 0x7FU, 0x6FU
};

static void TM_Delay(void) {
    for (volatile uint8_t k = 0U; k < 25U; k++) __NOP();
}

static void TM_WriteByte(uint8_t d) {
    for (uint8_t i = 0U; i < 8U; i++) {
        TM_CLK_L();
        if (d & 0x01U) TM_DIO_H(); else TM_DIO_L();
        TM_Delay();
        TM_CLK_H();
        TM_Delay();
        d >>= 1U;
    }
}

static void TM_SendCmd(uint8_t cmd) {
    TM_STB_L();
    TM_WriteByte(cmd);
    TM_STB_H();
}

/* Оновлення 8 цифр та ОБОХ рядів LED (8 верхніх + 8 нижніх) */
void TM1638_Update_DualRow(uint8_t speed_kmh, uint8_t top_mask,
                           uint8_t bot_mask, uint8_t err_code) {
    static uint8_t blink_cnt = 0U;
    blink_cnt++;

    /* Керування великим червоним LED на PC7 при будь-якій аварії */
    if (err_code != 0U && (blink_cnt & 0x02U)) {
        ALARM_LED_ON();
    } else {
        ALARM_LED_OFF();
    }

    uint8_t d[8] = {0U};
    if (err_code != 0U) {
        /* Вивід коду помилки "Err - 0X" на дисплей */
        d[0] = 0x79U; /* E */
        d[1] = 0x50U; /* r */
        d[2] = 0x50U; /* r */
        d[3] = 0x40U; /* - */
        d[4] = seg7_digits[0];
        d[5] = seg7_digits[err_code % 10U];
    } else {
        /* Штатний вивід: Режим, Швидкість та Вольтаж АКБ */
        d[0] = g_sys.sport_mode ? 0x6DU : 0x79U; /* S або E */
        d[1] = (speed_kmh >= 100U) ? seg7_digits[1] : 0x00U;
        d[2] = seg7_digits[(speed_kmh / 10U) % 10U];
        d[3] = seg7_digits[speed_kmh % 10U];
        uint16_t v_dec = g_sys.v_bat_mv / 100U;
        d[5] = seg7_digits[(v_dec / 100U) % 10U];
        d[6] = seg7_digits[(v_dec / 10U) % 10U] | 0x80U;
        d[7] = seg7_digits[v_dec % 10U];
    }

    TM_SendCmd(0x40U); /* Автоінкремент адреси пам'яті TM1638 */
    TM_STB_L();
    TM_WriteByte(0xC0U);
    for (uint8_t pos = 0U; pos < 8U; pos++) {
        TM_WriteByte(d[pos]); /* Парна адреса: 7-сегментна цифра */
        uint8_t led_byte = 0U;
        if (bot_mask & (1U << pos)) led_byte |= 0x01U; /* Нижній */
        if (top_mask & (1U << pos)) led_byte |= 0x02U; /* Верхній*/
        TM_WriteByte(led_byte); /* Непарна адреса: 2 ряди LED */
    }
    TM_STB_H();
    TM_SendCmd(0x8FU); /* Максимальна яскравість для сонця */
}
