/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_voice_odo.c                    *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-065)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (Голос 10км/г + Одо + Ерор)*
  *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 + W25Q128 (SPI1) + DAC1 (PA5)     *
 * ПРИЗНАЧЕННЯ: Черга голосових фраз із зовнішньої W25Q128,     *
 *              дублювання кожних 10 км/год (із гістерезисом),  *
 *              підрахунок одометра (1 км) та помилки E01..E08. *
 * РЕМАРКА:     1 км = 82555 змін датчиків Холла на колесі R17; *
 *              форматування <= 65 знаків у рядку.              *
 ****************************************************************/

#include "solar_magnate_bike.h"

/* ІНДЕКСИ АУДІОКЛІПІВ У ЗОВНІШНІЙ ПАМ'ЯТІ W25Q128 (16 МБ) */
#define CLIP_ERR_BASE      10U  /* 11..18 = Помилки E-01..E-08  */
#define CLIP_SPD_10_BASE   20U  /* 21..30 = 10, 20..100 км/год  */
#define CLIP_KM_PASSED     35U  /* Фраза "Пройдено кілометрів"  */

#define HALL_TICKS_PER_KM  82555UL /* 1000м / 2.035м * 168 тіків*/
#define VOICE_QUEUE_LEN    16U

static uint8_t  v_fifo[VOICE_QUEUE_LEN];
static uint8_t  v_head = 0U;
static uint8_t  v_tail = 0U;

static uint8_t  last_announced_dec = 0U; /* Останні 10 км/год  */
static uint32_t hall_odo_ticks     = 0U; /* Лічильник тіків км */
static uint32_t total_odo_km       = 0U; /* Загальний пробіг   */
static uint8_t  active_error_code  = 0U; /* 0 = ОК, 1..8 = Err */

/* 1. Додавання фрази в кільцеву чергу відтворення W25Q128 */
void Magnate_Voice_Push(uint8_t clip_id) {
    uint8_t next = (uint8_t)((v_head + 1U) % VOICE_QUEUE_LEN);
    if (next != v_tail) {
        v_fifo[v_head] = clip_id;
        v_head = next;
    }
}

/* 2. Озвучування кожних 10 км/год із гістерезисом +-3 км/год */
void Magnate_Speed_Announcer(uint8_t speed_kmh) {
    uint8_t curr_dec = speed_kmh / 10U;
    if (curr_dec == 0U) {
        last_announced_dec = 0U;
        return;
    }
    if (curr_dec > last_announced_dec) {
        if ((speed_kmh % 10U) >= 2U && curr_dec <= 10U) {
            last_announced_dec = curr_dec;
            Magnate_Voice_Push((uint8_t)(CLIP_SPD_10_BASE + curr_dec));
        }
    } else if (curr_dec < last_announced_dec) {
        if ((speed_kmh % 10U) <= 7U) {
            last_announced_dec = curr_dec;
            Magnate_Voice_Push((uint8_t)(CLIP_SPD_10_BASE + curr_dec));
        }
    }
}

/* 3. Підрахунок одометра (викликати в перериванні Холла) */
void Magnate_Odometer_Hall_Tick(void) {
    hall_odo_ticks++;
    if (hall_odo_ticks >= HALL_TICKS_PER_KM) {
        hall_odo_ticks = 0UL;
        total_odo_km++;
        Magnate_Voice_Push(CLIP_KM_PASSED);
        uint8_t km_dec = (uint8_t)((total_odo_km % 100UL) / 10UL);
        if (km_dec > 0U && km_dec <= 10U) {
            Magnate_Voice_Push((uint8_t)(CLIP_SPD_10_BASE + km_dec));
        }
    }
}

/* 4. Повна самодіагностика байка та озвучка аварій E-01..E-08 */
uint8_t Magnate_Diagnostics_Check(uint8_t hall_state,
                                  uint16_t gas_adc,
                                  uint16_t vbat_mv,
                                  int8_t t_mot, int8_t t_brd,
                                  uint8_t comp1_trip) {
    uint8_t err = 0U;

    if (hall_state == 0U || hall_state == 7U) {
        err = 1U; /* E-01: Збій датчиків Холла */
    } else if (gas_adc > 3950U) {
        err = 2U; /* E-02: Обрив ручки газу */
    } else if (t_mot >= 110) {
        err = 3U; /* E-03: Перегрів мотора QS 260 */
    } else if (t_brd >= 95) {
        err = 4U; /* E-04: Перегрів транзисторів Votol */
    } else if (comp1_trip) {
        err = 5U; /* E-05: Апаратне відсікання по струму */
    } else if (vbat_mv < 58000U) {
        err = 6U; /* E-06: Розряд АКБ нижче 58.0 В */
    }

    if (err != 0U && err != active_error_code) {
        active_error_code = err;
        Magnate_Voice_Push((uint8_t)(CLIP_ERR_BASE + err));
    } else if (err == 0U) {
        active_error_code = 0U;
    }
    return active_error_code;
}
