/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>        // memcpy
#include "audio.h"         // snimanie zvuku (modul audio.c + audio_port_f3.c)
#include "spectro.h"       // log-spektrum ramca (krok 9a)
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define REC_SAMPLES 16000     // 1 s nahravania (format datasetu)

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* Testovacia aplikacia: nahravanie do PC ('r' alebo tlacidlo) a overenie spektra ('f') */
uint32_t rec_left = 0;       // kolko vzoriek este poslat do PC
int16_t  frame[SPEC_N];      // 512 vzoriek ramca (2 bloky)
float    spec[SPEC_BINS];    // 257 hodnot spektra
uint8_t  f_req = 0;          // vyziadany ramec?
uint32_t f_fill = 0;         // kolko vzoriek je uz v ramci
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_SYSCFG);
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_PWR);

  /* System interrupt init*/
  NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);

  /* SysTick_IRQn interrupt configuration */
  NVIC_SetPriority(SysTick_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(),15, 0));

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  audio_init();                                   // ADC + DMA + TIM2, zmeranie DC offsetu

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  // pocitadlo taktov DWT (meranie casu)
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  /* prikazy z PC: 'r' = nahraj 1 s, 'f' = posli spektrum jedneho ramca */
	  if (LL_USART_IsActiveFlag_ORE(USART2)) LL_USART_ClearFlag_ORE(USART2);
	  if (LL_USART_IsActiveFlag_RXNE(USART2))
	  {
	      uint8_t c = LL_USART_ReceiveData8(USART2);
	      if (c == 'r') rec_left = REC_SAMPLES;
	      else if (c == 'f') { f_req = 1; f_fill = 0; }
	  }

	  const int16_t *blk = audio_poll();              // 256 novych vzoriek alebo NULL
	  if (blk)
	  {
	      if (audio_button_pressed() && rec_left == 0)  // tlacidlo = nahraj 1 s
	          rec_left = REC_SAMPLES;

	      if (f_req)                                    // krok 9a: ramec 512 = 2 bloky
	      {
	          memcpy(&frame[f_fill], blk, AUDIO_BLOCK * sizeof(int16_t));
	          f_fill += AUDIO_BLOCK;
	          if (f_fill >= SPEC_N)
	          {
	              uint32_t t0 = DWT->CYCCNT;
	              spectro_frame(frame, spec);
	              uint32_t cyc = DWT->CYCCNT - t0;

	              usart2_send_bytes((const uint8_t *)frame, sizeof(frame));
	              usart2_send_bytes((const uint8_t *)spec,  sizeof(spec));
	              usart2_send_bytes((const uint8_t *)&cyc,  sizeof(cyc));
	              f_req = 0;
	          }
	      }

	      if (rec_left)                                 // krok 7/8: posielanie do PC
	      {
	          uint32_t n = (rec_left < AUDIO_BLOCK) ? rec_left : AUDIO_BLOCK;
	          usart2_send_bytes((const uint8_t *)blk, n * sizeof(int16_t));
	          rec_left -= n;
	      }
	  }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  LL_FLASH_SetLatency(LL_FLASH_LATENCY_2);
  while(LL_FLASH_GetLatency()!= LL_FLASH_LATENCY_2)
  {
  }
  LL_RCC_HSI_Enable();

   /* Wait till HSI is ready */
  while(LL_RCC_HSI_IsReady() != 1)
  {

  }
  LL_RCC_HSI_SetCalibTrimming(16);
  LL_RCC_PLL_ConfigDomain_SYS(LL_RCC_PLLSOURCE_HSI_DIV_2, LL_RCC_PLL_MUL_16);
  LL_RCC_PLL_Enable();

   /* Wait till PLL is ready */
  while(LL_RCC_PLL_IsReady() != 1)
  {

  }
  LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
  LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_2);
  LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_1);
  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL);

   /* Wait till System clock is ready */
  while(LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_PLL)
  {

  }
  LL_Init1msTick(64000000);
  LL_SetSystemCoreClock(64000000);
  LL_RCC_SetADCClockSource(LL_RCC_ADC12_CLKSRC_PLL_DIV_1);
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
