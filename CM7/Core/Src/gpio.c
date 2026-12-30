/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   This file provides code for the configuration
  *          of all used GPIO pins.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "gpio.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/*----------------------------------------------------------------------------*/
/* Configure GPIO                                                             */
/*----------------------------------------------------------------------------*/
/* USER CODE BEGIN 1 */
static void gpio_set_output(GPIO_TypeDef *port, uint32_t pin){
    port->MODER &= ~(0x3U << (2U * pin));
    port->MODER |=  (0x1U << (2U * pin));
}


void gpio_led_init(void){
    RCC->AHB4ENR |= GPIOAEN;

    volatile uint32_t dummy = RCC->AHB4ENR;

    (void)dummy;

    gpio_set_output(GPIOA, LED_UP_PIN);
    gpio_set_output(GPIOA, LED_DOWN_PIN);
    gpio_set_output(GPIOA, LED_LEFT_PIN);
    gpio_set_output(GPIOA, LED_RIGHT_PIN);
    gpio_set_output(GPIOA, LED_UNDEF_PIN);

    GPIOA->ODR &= ~(LED_UP_MASK | LED_DOWN_MASK | LED_LEFT_MASK |
                    LED_RIGHT_MASK | LED_UNDEF_MASK);
}
/* USER CODE END 1 */

/** Configure pins
     PC15-OSC32_OUT (OSC32_OUT)   ------> RCC_OSC32_OUT
     PC14-OSC32_IN (OSC32_IN)   ------> RCC_OSC32_IN
     PH1-OSC_OUT (PH1)   ------> RCC_OSC_OUT
     PH0-OSC_IN (PH0)   ------> RCC_OSC_IN
*/
void MX_GPIO_Init(void)
{

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();


}

/* USER CODE BEGIN 2 */

/* USER CODE END 2 */
