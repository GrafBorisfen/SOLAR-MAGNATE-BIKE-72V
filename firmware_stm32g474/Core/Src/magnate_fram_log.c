/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_fram_log.c                     *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-018)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v5.1.0-PRO-DASH (FRAM FM24CL64 + W25Q128 Audio) *
 *               Козак =GrafBorisfen=                           *
 * ПРИСТРІЙ:    STM32G474RET6 (I2C1 PB8/9, SPI1 PA15/PB3..5)    *
 * ПРИЗНАЧЕННЯ: 1) Збереження одометра, ємності АКБ та PIN у    *
 *                 енергонезалежну FRAM FM24CL64 за 10 мкс;     *
 *              2) Читання аудіо-потоку 8 кГц із W25Q128 (16МБ) *
 *                 та видача на DAC1_CH2 (PA5).                 *
 * РЕМАРКА:     Стандарт <= 65 знаків у рядку.                  *
 ****************************************************************/

#include "solar_magnate_bike.h"

extern I2C_HandleTypeDef hi2c1;
extern SPI_HandleTypeDef hspi1;

#define FRAM_I2C_ADDR    (0x50U << 1) /* Адреса FM24CL64 (0xA0) */
#define FRAM_MAGIC_WORD  0x4D475435UL /* Маркер валідності MGT5 */

#define W25_CS_LOW()     (GPIOA->BSRR = GPIO_BSRR_BR15)
#define W25_CS_HIGH()    (GPIOA->BSRR = GPIO_BSRR_BS15)

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t odo_m;
    uint16_t rem_mah;
    uint8_t  soh_pct;
    uint8_t  crc8;
} Fram_State_t;

/* АУДІО-ПРОГРАВАЧ ІЗ ЗОВНІШНЬОЇ ФЛЕШКИ W25Q128 */
static volatile uint32_t audio_curr_addr = 0UL;
static volatile uint32_t audio_rem_bytes = 0UL;

/* 1. Запис стану байка у FM24CL64 (викликати при RPM == 0) */
void Magnate_FRAM_Save(uint32_t odo_m, uint16_t rem_mah,
                       uint8_t soh_pct) {
    Fram_State_t st;
    st.magic   = FRAM_MAGIC_WORD;
    st.odo_m   = odo_m;
    st.rem_mah = rem_mah;
    st.soh_pct = soh_pct;
    st.crc8    = (uint8_t)(odo_m ^ rem_mah ^ soh_pct ^ 0xA5U);

    HAL_I2C_Mem_Write(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                      I2C_MEMADD_SIZE_16BIT,
                      (uint8_t *)&st, sizeof(st), 10U);
}

/* 2. Відновлення одометра та АКБ із FM24CL64 при увімкненні */
uint8_t Magnate_FRAM_Load(uint32_t *odo_m, uint16_t *rem_mah,
                          uint8_t *soh_pct) {
    Fram_State_t st = {0};
    if (HAL_I2C_Mem_Read(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                         I2C_MEMADD_SIZE_16BIT,
                         (uint8_t *)&st, sizeof(st), 10U) != HAL_OK) {
        return 0U;
    }
    uint8_t chk = (uint8_t)(st.odo_m ^ st.rem_mah ^
                            st.soh_pct ^ 0xA5U);
    if (st.magic == FRAM_MAGIC_WORD && st.crc8 == chk) {
        *odo_m   = st.odo_m;
        *rem_mah = st.rem_mah;
        *soh_pct = st.soh_pct;
        return 1U;
    }
    return 0U;
}

/* 3. Запуск відтворення кліпу за індексом із таблиці W25Q128 */
void Magnate_W25_PlayClip(uint8_t clip_id) {
    if (clip_id >= 64U) return;
    uint8_t cmd[4] = {0x03U, 0x00U, (uint8_t)(clip_id >> 5),
                      (uint8_t)(clip_id << 3)};
    uint32_t hdr[2] = {0UL, 0UL};

    W25_CS_LOW();
    HAL_SPI_Transmit(&hspi1, cmd, 4U, 5U);
    HAL_SPI_Receive(&hspi1, (uint8_t *)hdr, 8U, 5U);
    W25_CS_HIGH();

    if (hdr[0] >= 512UL && hdr[1] > 0UL && hdr[1] < 200000UL) {
        audio_curr_addr = hdr[0];
        audio_rem_bytes = hdr[1];
    }
}

/* 4. Видача одного 12-біт семпла на DAC1 (PA5) у TIM6 (8 кГц) */
void Magnate_Audio_8kHz_ISR(void) {
    if (audio_rem_bytes >= 2UL) {
        uint8_t cmd[4] = {
            0x03U,
            (uint8_t)(audio_curr_addr >> 16),
            (uint8_t)(audio_curr_addr >> 8),
            (uint8_t)(audio_curr_addr)
        };
        uint16_t sample12 = 2048U;
        W25_CS_LOW();
        HAL_SPI_Transmit(&hspi1, cmd, 4U, 1U);
        HAL_SPI_Receive(&hspi1, (uint8_t *)&sample12, 2U, 1U);
        W25_CS_HIGH();

        DAC1->DHR12R2 = (sample12 & 0x0FFFU);
        audio_curr_addr += 2UL;
        audio_rem_bytes -= 2UL;
    } else {
        DAC1->DHR12R2 = 2048U; /* Тиша на середній точці 1.65 В */
    }
}
