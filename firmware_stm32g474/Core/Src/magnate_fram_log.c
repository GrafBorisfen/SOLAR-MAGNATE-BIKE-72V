/****************************************************************
 * ФАЙЛ:        Core/Src/magnate_fram_log.c                     *
 * ДАТА:        19.12.2026 (Редакція 2026-12-19-019)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v5.1.0-MEM-ENGINE (FRAM FM24CL64 + W25Q128 SPI) *
 *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (I2C1 PB8/PB9 + SPI1 PA15/PB3..5) *
 * ПРИЗНАЧЕННЯ: Миттєве збереження одометра, АКБ і статусу     *
 *              охорони у FRAM за 10 мкс + читання 12-біт PCM   *
 *              голосу з W25Q128 (16 МБ) для DAC1_CH2 (PA5).    *
 ****************************************************************/

#include "solar_magnate_bike.h"

extern I2C_HandleTypeDef hi2c1;
extern SPI_HandleTypeDef hspi1;

#define FRAM_I2C_ADDR    (0x50U << 1) /* FM24CL64 (A0..A2=GND)  */
#define FRAM_MAGIC_KEY   0x4D475431UL /* Маркер "MGT1"          */
#define W25Q_CS_LOW()    (GPIOA->BSRR = GPIO_BSRR_BR15)
#define W25Q_CS_HIGH()   (GPIOA->BSRR = GPIO_BSRR_BS15)

typedef struct __attribute__((packed)) {
    uint32_t magic;          /* Контрольний підпис "MGT1"       */
    uint32_t odo_meters;     /* Повний пробіг байка (у метрах)  */
    uint16_t rem_mah;        /* Залишок ємності АКБ (мА·год)    */
    uint8_t  soh_pct;        /* Здоров'я батареї SOH (%)        */
    uint8_t  lock_state;     /* 1 = На охороні, 0 = Розблоковано*/
    uint32_t crc_sum;        /* Контрольна сума цілісності      */
} Magnate_FramRecord_t;

/* 1. Запис паспорта байка у FRAM FM24CL64 (ресурс 10^14 циклів) */
void Magnate_FRAM_SaveState(uint32_t odo_m, uint16_t rem_mah,
                            uint8_t soh, uint8_t locked) {
    Magnate_FramRecord_t rec;
    rec.magic      = FRAM_MAGIC_KEY;
    rec.odo_meters = odo_m;
    rec.rem_mah    = rem_mah;
    rec.soh_pct    = soh;
    rec.lock_state = locked;
    rec.crc_sum    = rec.magic ^ rec.odo_meters ^
                     ((uint32_t)rem_mah << 8) ^ soh ^ locked;

    HAL_I2C_Mem_Write(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                      I2C_MEMADD_SIZE_16BIT, (uint8_t *)&rec,
                      sizeof(rec), 10U);
}

/* 2. Відновлення пробігу та ємності АКБ при ввімкненні ключа */
uint8_t Magnate_FRAM_LoadState(uint32_t *odo_m, uint16_t *rem_mah,
                               uint8_t *soh, uint8_t *locked) {
    Magnate_FramRecord_t rec = {0};
    if (HAL_I2C_Mem_Read(&hi2c1, FRAM_I2C_ADDR, 0x0000U,
                         I2C_MEMADD_SIZE_16BIT, (uint8_t *)&rec,
                         sizeof(rec), 10U) != HAL_OK) {
        return 0U;
    }
    uint32_t chk = rec.magic ^ rec.odo_meters ^
                   ((uint32_t)rec.rem_mah << 8) ^
                   rec.soh_pct ^ rec.lock_state;
    if (rec.magic == FRAM_MAGIC_KEY && rec.crc_sum == chk) {
        *odo_m   = rec.odo_meters;
        *rem_mah = rec.rem_mah;
        *soh     = rec.soh_pct;
        *locked  = rec.lock_state;
        return 1U;
    }
    return 0U; /* Перший запуск чистої мікросхеми FRAM */
}

/* 3. Читання таблиці адрес голосового кліпу з W25Q128 (SPI1) */
void Magnate_W25Q_ReadClipInfo(uint8_t clip_id, uint32_t *offset,
                               uint32_t *byte_len) {
    uint32_t hdr_addr = (uint32_t)clip_id * 8UL;
    uint8_t cmd[4] = {
        0x03U, /* Команда Read Data W25Q128 */
        (uint8_t)(hdr_addr >> 16),
        (uint8_t)(hdr_addr >> 8),
        (uint8_t)(hdr_addr)
    };
    uint8_t buf[8] = {0};

    W25Q_CS_LOW();
    HAL_SPI_Transmit(&hspi1, cmd, 4U, 5U);
    HAL_SPI_Receive(&hspi1, buf, 8U, 5U);
    W25Q_CS_HIGH();

    *offset   = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
                ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
    *byte_len = (uint32_t)buf[4] | ((uint32_t)buf[5] << 8) |
                ((uint32_t)buf[6] << 16) | ((uint32_t)buf[7] << 24);
}
