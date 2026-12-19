/****************************************************************
 * ФАЙЛ:        Core/Src/tm1638_dash.c                         *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-051)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (Пульт TM1638 + PIN-замок) *
  *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (PC10=STB, PC11=CLK, PC12=DIO)    *
 * ПРИЗНАЧЕННЯ: Вивід швидкості, напруги АКБ, температури мотора*
 *              та опитування кнопок S1..S8 на кермі.           *
 ****************************************************************/

#include "solar_magnate_bike.h"

#define TM_STB_H()  (GPIOC->BSRR = GPIO_BSRR_BS10)
#define TM_STB_L()  (GPIOC->BSRR = GPIO_BSRR_BR10)
#define TM_CLK_H()  (GPIOC->BSRR = GPIO_BSRR_BS11)
#define TM_CLK_L()  (GPIOC->BSRR = GPIO_BSRR_BR11)
#define TM_DIO_H()  (GPIOC->BSRR = GPIO_BSRR_BS12)
#define TM_DIO_L()  (GPIOC->BSRR = GPIO_BSRR_BR12)

static void TM_WriteByte(uint8_t d) {
    for (uint8_t i = 0U; i < 8U; i++) {
        TM_CLK_L();
        if (d & 0x01U) TM_DIO_H(); else TM_DIO_L();
        for (volatile uint8_t k = 0U; k < 25U; k++) __NOP();
        TM_CLK_H();
        d >>= 1U;
    }
}
