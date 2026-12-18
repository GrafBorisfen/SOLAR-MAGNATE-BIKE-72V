/****************************************************************
 * ФАЙЛ:        Core/Src/main.c                                 *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-067)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (Головний цикл керування)  *
 * СПІВДРУЖНІСТЬ: Козак =GrafBorisfen= & AI Engineering Council  *
 * ПРИСТРІЙ:    STM32G474RET6 (170 МГц, CORDIC, TIM1, USART1)   *
 * ПРИЗНАЧЕННЯ: Ініціалізація периферії, запуск 6 каналів ШІМ   *
 *              із Dead-Time та цикл опитування пульта TM1638.  *
 * РЕМАРКА:     Форматування <= 65 знаків у рядку.              *
 ****************************************************************/

#include "main.h"
#include "solar_magnate_bike.h"

extern TIM_HandleTypeDef    htim1;
extern TIM_HandleTypeDef    htim2;
extern TIM_HandleTypeDef    htim6;
extern ADC_HandleTypeDef    hadc1;
extern ADC_HandleTypeDef    hadc2;
extern CORDIC_HandleTypeDef hcordic;
extern DAC_HandleTypeDef    hdac1;

volatile int32_t  g_i_bat_ma = 0;
volatile uint16_t g_v_bat_mv = 72000U;
extern volatile uint8_t  g_bike_unlocked;
extern volatile uint16_t g_wheel_rpm;

int main(void) {
    HAL_Init();
    SystemClock_Config();

    /* Запуск прискорювача CORDIC, ЦАП звуку та таймерів */
    HAL_CORDIC_Init(&hcordic);
    HAL_DAC_Start(&hdac1, DAC_CHANNEL_2);
    HAL_TIM_Base_Start(&htim2);
    HAL_TIM_Base_Start_IT(&htim6);
    HAL_ADCEx_InjectedStart_IT(&hadc1);
    HAL_ADCEx_InjectedStart(&hadc2);

    /* Старт 6 каналів ШІМ TIM1 із мертвим часом 600 нс */
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
    HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
    HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_3);

    Magnate_Telemetry_t tel = {0};
    tel.magic   = TELEMETRY_MAGIC_ID;
    tel.soh_pct = 100U;

    while (1) {
        uint8_t spd = (uint8_t)((g_wheel_rpm * WHEEL_CIRCUM_MM *
                      60UL) / 1000000UL);
        extern void Magnate_Speed_Announcer(uint8_t speed_kmh);
        Magnate_Speed_Announcer(spd);

        tel.v_bat_mv  = g_v_bat_mv;
        tel.i_bat_ma  = g_i_bat_ma;
        tel.rpm_wheel = g_wheel_rpm;
        Magnate_Send_Telemetry(&tel);

        HAL_Delay(50); /* Цикл оновлення 20 Гц */
    }
}