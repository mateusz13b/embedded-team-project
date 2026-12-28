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
#include <stdio.h>
#include <string.h>        // memcpy
#include "spectro.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define ADC_BUF_LEN 512
#define REC_SAMPLES 16000     // 1 s

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
uint16_t adc_buf[ADC_BUF_LEN];
volatile uint8_t half_ready = 0, full_ready = 0;
int16_t pcm[ADC_BUF_LEN / 2];      // 256
uint16_t dc_offset = 0;
uint32_t rec_left = 0;
int16_t frame[SPEC_N];      // 512
float   spec[SPEC_BINS];    // 257
uint8_t  f_req = 0;          // vyziadany ramec?
uint32_t f_fill = 0;         // kolko vzoriek je uz v ramci
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void process_half(const uint16_t *src, int16_t *dst, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
    {
        int32_t s = ((int32_t)src[i] - dc_offset) * 16;
        if (s > 32767)  s = 32767;      // ochrana proti preteceniu
        if (s < -32768) s = -32768;
        dst[i] = (int16_t)s;
    }
}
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
  LL_ADC_StartCalibration(ADC1, LL_ADC_SINGLE_ENDED);
  while (LL_ADC_IsCalibrationOnGoing(ADC1));
  LL_mDelay(1);
  LL_ADC_Enable(ADC1);
  while (!LL_ADC_IsActiveFlag_ADRDY(ADC1));

  LL_DMA_ConfigAddresses(DMA1, LL_DMA_CHANNEL_1,
          LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA),
          (uint32_t)adc_buf,
          LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
  LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_1, ADC_BUF_LEN);
  LL_DMA_EnableIT_HT(DMA1, LL_DMA_CHANNEL_1);
  LL_DMA_EnableIT_TC(DMA1, LL_DMA_CHANNEL_1);
  LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_1);

  LL_ADC_REG_StartConversion(ADC1);
  LL_TIM_EnableCounter(TIM2);
  while (!full_ready);
  full_ready = 0;
  uint32_t sum = 0;
  for (uint32_t i = 0; i < ADC_BUF_LEN; i++) sum += adc_buf[i];
  dc_offset = sum / ADC_BUF_LEN;
  half_ready = 0;
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  const uint16_t *src = 0;

	  if (LL_USART_IsActiveFlag_ORE(USART2)) LL_USART_ClearFlag_ORE(USART2);

	  if (LL_USART_IsActiveFlag_RXNE(USART2))
	  {
	      uint8_t c = LL_USART_ReceiveData8(USART2);
	      if (c == 'r') rec_left = REC_SAMPLES;
	      else if (c == 'f') { f_req = 1; f_fill = 0; }
	  }

	  if (half_ready) { half_ready = 0; src = &adc_buf[0]; }
	  if (full_ready) { full_ready = 0; src = &adc_buf[ADC_BUF_LEN / 2]; }

	  if (src)
	  {
	      process_half(src, pcm, ADC_BUF_LEN / 2);

		  if (f_req)
		  {
		      memcpy(&frame[f_fill], pcm, sizeof(pcm));    // + 256
		      f_fill += ADC_BUF_LEN / 2;
		      if (f_fill >= SPEC_N)                        // 512 from 2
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

	      static uint8_t released_cnt = 0, armed = 0;
	      uint8_t pressed = !LL_GPIO_IsInputPinSet(GPIOA, LL_GPIO_PIN_12);

	      if (!pressed)
	      {
	          if (released_cnt < 4) released_cnt++;
	          else armed = 1;
	      }
	      else
	      {
	          released_cnt = 0;
	          if (armed && rec_left == 0)
	          {
	              rec_left = REC_SAMPLES;
	              armed = 0;
	          }
	      }
	      if (rec_left)
	      {
	          uint32_t n = (rec_left < ADC_BUF_LEN / 2) ? rec_left : ADC_BUF_LEN / 2;
	          usart2_send_bytes((const uint8_t *)pcm, n * 2);   // int16 - 2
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
