/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_fram_log.c                    *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-019)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v5.1.0-PRO-DASH (FRAM FM24CL64 + W25Q128 Audio) *
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (I2C1 PB8/PB9 + SPI1 PA15/PB3..5) *
 * ПРИЗНАЧЕННЯ: Миттєве збереження одометра та ємності АКБ у    *
 *              FRAM (10^14 циклів) + читання голосу W25Q128.   *
 * РЕМАРКА:     Форматування <= 65 знаків у рядку.              *
 ****************************************************************/

#include "solar_magnate_bike.h"

#define FRAM_I2C_ADDR    (0x50U << 1)
#define FRAM_MAGIC_WORD  0x4D475435UL /* "MGT5" */
#define W25Q_CS_LOW()    (GPIOA->BSRR = GPIO_BSRR_BR15)
#define W25Q_CS_HIGH()   (GPIOA->BSRR = GPIO_BSRR_BS15)

extern I2C_HandleTypeDef hi2c1;
extern SPI_HandleTypeDef hspi1;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t odo_meters;
    uint16_t rem_mah;
    uint8_t  soh_pct;
    uint8_t  crc_xor;
} Magnate_FramRecord_t;

static volatile uint32_t audio_cur_addr  = 0UL;
static volatile uint32_t audio_bytes_rem = 0UL;

static uint8_t Calc_XOR(const Magnate_FramRecord_t *rec) {
    const uint8_t *p = (const uint8_t *)rec;
    uint8_t x = 0x5AU;
    for (uint8_t i = 0U; i < sizeof(*rec) - 1U; i++) {
        x ^= p[i];
    }
    return x;
}

/* 1. Завантаження одометра та АКБ із FM24CL64 при старті */
void Magnate_FRAM_Load(uint32_t *odo_m, uint16_t *rem_mah,
                       uint8_t *soh_pct) {
    Magnate_FramRecord_t rec = {0};
    if (HAL_I2C_Mem_Read(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                         I2C_MEMADD_SIZE_16BIT, (uint8_t *)&rec,
                         sizeof(rec), 10U) == HAL_OK) {
        if (rec.magic == FRAM_MAGIC_WORD &&
            rec.crc_xor == Calc_XOR(&rec)) {
            *odo_m   = rec.odo_meters;
            *rem_mah = rec.rem_mah;
            *soh_pct = rec.soh_pct;
            return;
        }
    }
    *odo_m   = 0UL;
    *rem_mah = 32000U;
    *soh_pct = 100U;
}

/* 2. Миттєве збереження стану в FM24CL64 (за 10 мкс без зносу) */
void Magnate_FRAM_Save(uint32_t odo_m, uint16_t rem_mah,
                       uint8_t soh_pct) {
    Magnate_FramRecord_t rec;
    rec.magic      = FRAM_MAGIC_WORD;
    rec.odo_meters = odo_m;
    rec.rem_mah    = rem_mah;
    rec.soh_pct    = soh_pct;
    rec.crc_xor    = Calc_XOR(&rec);
    HAL_I2C_Mem_Write(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                      I2C_MEMADD_SIZE_16BIT, (uint8_t *)&rec,
                      sizeof(rec), 10U);
}

/* 3. Запуск відтворення голосового кліпу #clip_id із W25Q128 */
void Magnate_W25Q_PlayClip(uint8_t clip_id) {
    if (clip_id >= 64U) return;
    uint8_t cmd[4] = {0x03U, 0x00U,
                      (uint8_t)((clip_id * 8U) >> 8),
                      (uint8_t)((clip_id * 8U) & 0xFFU)};
    uint32_t meta[2] = {0UL, 0UL};
    W25Q_CS_LOW();
    HAL_SPI_Transmit(&hspi1, cmd, 4U, 5U);
    HAL_SPI_Receive(&hspi1, (uint8_t *)meta, 8U, 5U);
    W25Q_CS_HIGH();
    if (meta[0] >= 512UL && meta[1] > 0UL &&
        meta[1] < 65536UL) {
        audio_cur_addr  = meta[0];
        audio_bytes_rem = meta[1];
    }
}

/* 4. Потокова вибірка 8 кГц для TIM6 -> DAC1_CH2 (PA5) */
uint16_t Magnate_W25Q_NextSample12(void) {
    if (audio_bytes_rem < 2UL) return 2048U;
    uint8_t cmd[4] = {0x03U,
                      (uint8_t)(audio_cur_addr >> 16),
                      (uint8_t)(audio_cur_addr >> 8),
                      (uint8_t)(audio_cur_addr & 0xFFU)};
    uint16_t sample = 2048U;
    W25Q_CS_LOW();
    HAL_SPI_Transmit(&hspi1, cmd, 4U, 2U);
    HAL_SPI_Receive(&hspi1, (uint8_t *)&sample, 2U, 2U);
    W25Q_CS_HIGH();
    audio_cur_addr  += 2UL;
    audio_bytes_rem -= 2UL;
    return (sample & 0x0FFFU);
}
