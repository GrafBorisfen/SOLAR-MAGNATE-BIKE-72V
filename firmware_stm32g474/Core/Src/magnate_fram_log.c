/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_fram_log.c                     *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-019)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v5.1.0-PRO-DASH (FRAM FM24CL64 + W25Q128 Audio) *
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (I2C1 PB8/PB9 + SPI1 PA15/PB3..5) *
 * ПРИЗНАЧЕННЯ: Миттєве збереження одометра, А·год, SOH % та    *
 *              стану охорони в FM24CL64 FRAM + потокове читання*
 *              голосових семплів 8 кГц із W25Q128 у DAC1 (PA5).*
 ****************************************************************/

#include "solar_magnate_bike.h"

extern I2C_HandleTypeDef hi2c1;
extern SPI_HandleTypeDef hspi1;

#define FRAM_I2C_ADDR      (0x50U << 1)
#define FRAM_MAGIC_SIGN    0x4D47U  /* Маркер "MG" у FRAM */
#define W25Q_CS_LOW()      (GPIOA->BSRR = GPIO_BSRR_BR15)
#define W25Q_CS_HIGH()     (GPIOA->BSRR = GPIO_BSRR_BS15)

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint32_t odo_m;
    uint16_t rem_mah;
    uint8_t  soh_pct;
    uint8_t  lock_state;
    uint16_t crc16;
} Magnate_FramRecord_t;

static volatile uint32_t audio_cur_addr = 0UL;
static volatile uint32_t audio_rem_len  = 0UL;

static uint16_t Calc_CRC16(const uint8_t *buf, uint16_t len) {
    uint16_t crc = 0xFFFFU;
    for (uint16_t i = 0U; i < len; i++) {
        crc ^= buf[i];
        for (uint8_t b = 0U; b < 8U; b++) {
            crc = (crc & 1U) ? ((crc >> 1) ^ 0xA001U) : (crc >> 1);
        }
    }
    return crc;
}

/* 1. Читання паспорта байка з FRAM FM24CL64 при ввімкненні */
void Magnate_FRAM_Load(uint32_t *odo_m, uint16_t *rem_mah,
                       uint8_t *soh_pct) {
    Magnate_FramRecord_t rec = {0};
    if (HAL_I2C_Mem_Read(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                         I2C_MEMADD_SIZE_16BIT, (uint8_t *)&rec,
                         sizeof(rec), 10U) == HAL_OK) {
        uint16_t c = Calc_CRC16((uint8_t *)&rec,
                                (uint16_t)(sizeof(rec) - 2U));
        if (rec.magic == FRAM_MAGIC_SIGN && rec.crc16 == c) {
            *odo_m   = rec.odo_m;
            *rem_mah = rec.rem_mah;
            *soh_pct = rec.soh_pct;
        }
    }
}

/* 2. Миттєвий запис у FRAM при зупинці (RPM == 0) */
void Magnate_FRAM_Save(uint32_t odo_m, uint16_t rem_mah,
                       uint8_t soh_pct, uint8_t lock_state) {
    Magnate_FramRecord_t rec;
    rec.magic      = FRAM_MAGIC_SIGN;
    rec.odo_m      = odo_m;
    rec.rem_mah    = rem_mah;
    rec.soh_pct    = soh_pct;
    rec.lock_state = lock_state;
    rec.crc16      = Calc_CRC16((uint8_t *)&rec,
                                (uint16_t)(sizeof(rec) - 2U));
    HAL_I2C_Mem_Write(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                      I2C_MEMADD_SIZE_16BIT, (uint8_t *)&rec,
                      sizeof(rec), 10U);
}

/* 3. Запуск відтворення голосового кліпу #id із W25Q128 */
void Magnate_W25Q_StartClip(uint8_t clip_id) {
    if (clip_id >= 64U) return;
    uint8_t cmd[4] = {0x03U, 0U, (uint8_t)((clip_id * 8U) >> 8),
                      (uint8_t)(clip_id * 8U)};
    uint32_t hdr[2] = {0UL, 0UL};
    W25Q_CS_LOW();
    HAL_SPI_Transmit(&hspi1, cmd, 4U, 5U);
    HAL_SPI_Receive(&hspi1, (uint8_t *)hdr, 8U, 5U);
    W25Q_CS_HIGH();
    if (hdr[0] >= 512UL && hdr[1] > 0UL && hdr[1] < 200000UL) {
        audio_cur_addr = hdr[0];
        audio_rem_len  = hdr[1];
    }
}

/* 4. Вибірка 12-біт семпла 8 кГц для DAC1_CH2 (PA5) */
uint16_t Magnate_W25Q_NextSample12(void) {
    if (audio_rem_len < 2UL) return 2048U; /* Тиша 1.65 В */
    uint8_t cmd[4] = {0x03U, (uint8_t)(audio_cur_addr >> 16),
                      (uint8_t)(audio_cur_addr >> 8),
                      (uint8_t)(audio_cur_addr)};
    uint16_t s12 = 2048U;
    W25Q_CS_LOW();
    HAL_SPI_Transmit(&hspi1, cmd, 4U, 2U);
    HAL_SPI_Receive(&hspi1, (uint8_t *)&s12, 2U, 2U);
    W25Q_CS_HIGH();
    audio_cur_addr += 2UL;
    audio_rem_len  -= 2UL;
    return (uint16_t)(s12 & 0x0FFFU);
}
