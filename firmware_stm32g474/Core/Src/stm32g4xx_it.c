/****************************************************************
 * ФАЙЛ:        Core/Src/stm32g4xx_it.c                         *
 * ДАТА:        18.12.2026 (Редакція 2026-12-18-067)            *
 * ПРОЄКТ:      СуперЕлектроБайк Сонячного Магната (72V, 474)   *
 * ВЕРСІЯ ПЗ:   v4.5.0-SOLAR-MAGNATE (Вектори переривань)       *
  *              Козак =GrafBorisfen=                            *
 * ПРИСТРІЙ:    STM32G474RET6 (ADC 25 кГц, SysTick 1 кГц, EXTI) *
 * ПРИЗНАЧЕННЯ: Виклик швидкого FOC (25 кГц), кулонометра АКБ   *
 *              (1 мс), давачів Холла та аудіомагнітофона.      *
 * РЕМАРКА:     Форматування <= 65 знаків у рядку.              *
 ****************************************************************/

#include "main.h"
#include "stm32g4xx_it.h"
#include "solar_magnate_bike.h"

extern ADC_HandleTypeDef hadc1;
extern ADC_HandleTypeDef hadc2;
extern TIM_HandleTypeDef htim6;

/* 1. Системний таймер 1 кГц (1 мс): підрахунок ємності АКБ */
void SysTick_Handler(void) {
    HAL_IncTick();
    /* Передаємо миттєвий струм АКБ (мА) і напругу (мВ) */
    extern volatile int32_t  g_i_bat_ma;
    extern volatile uint16_t g_v_bat_mv;
    Magnate_Battery_1ms_Tick(g_i_bat_ma, g_v_bat_mv);
}

/* 2. Швидке переривання АЦП 25 кГц: векторний контур FOC */
void ADC1_2_IRQHandler(void) {
    if (ADC1->ISR & ADC_ISR_JEOS) {
        ADC1->ISR = ADC_ISR_JEOS;
        int16_t ia = (int16_t)(ADC1->JDR1 - 2048U);
        int16_t ib = (int16_t)(ADC2->JDR1 - 2048U);
        Magnate_FOC_25kHz_Step(ia, ib);
    }
}

/* 3. Переривання 8 кГц (TIM6): вивід звуку на DAC1 (PA5) */
void TIM6_DAC_IRQHandler(void) {
    if (TIM6->SR & TIM_SR_UIF) {
        TIM6->SR = ~TIM_SR_UIF;
        extern void Magnate_Audio_8kHz_ISR(void);
        Magnate_Audio_8kHz_ISR();
    }
}

/* 4. Переривання датчиків Холла мотора QS 260 (PC0..PC2) */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    if (GPIO_Pin == GPIO_PIN_0 || GPIO_Pin == GPIO_PIN_1 ||
        GPIO_Pin == GPIO_PIN_2) {
        Magnate_Hall_EXTI_Update();
        extern void Magnate_Odometer_Hall_Tick(void);
        Magnate_Odometer_Hall_Tick();
    }
}
