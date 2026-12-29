/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    gpio.h
  * @brief   This file contains all the function prototypes for
  *          the gpio.c file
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
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __GPIO_H__
#define __GPIO_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#define GPIOAEN		(1U<<0)

#define LED_UP_PIN      1U   /* PA1 - UP */
#define LED_DOWN_PIN    2U   /* PA2 - DOWN */
#define LED_LEFT_PIN    3U   /* PA3 - LEFT */
#define LED_RIGHT_PIN   4U   /* PA4 - RIGHT */
#define LED_UNDEF_PIN   5U   /* PA5 - UNDEFINED */


#define LED_UP_MASK     (1U << LED_UP_PIN)
#define LED_DOWN_MASK   (1U << LED_DOWN_PIN)
#define LED_LEFT_MASK   (1U << LED_LEFT_PIN)
#define LED_RIGHT_MASK  (1U << LED_RIGHT_PIN)
#define LED_UNDEF_MASK  (1U << LED_UNDEF_PIN)


/* USER CODE END Includes */

/* USER CODE BEGIN Private defines */
// 4 LEDs for direction and 1 for undefined
// PA1 = UP
// PA2 = DOWN
// PA3 = LEFT
// PA4 = RIGHT
// PA5 = UNDEFINED


/* USER CODE END Private defines */

void MX_GPIO_Init(void);

/* USER CODE BEGIN Prototypes */
static void gpio_set_output(GPIO_TypeDef *port, uint32_t pin);
void gpio_led_init(void);
/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif
#endif /*__ GPIO_H__ */

