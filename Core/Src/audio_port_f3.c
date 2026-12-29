/**
 * audio_port_f3.c – hardverova cast modulu audio pre STM32F303 (NUCLEO-F303K8)
 *
 * Predpoklady z CubeMX (.ioc):
 *   ADC1 IN1 (PA0 = A0), 12 bit, ext. trigger TIM2 TRGO (rising), Sampling 61.5 cyklov,
 *   DMA Continuous Requests, DMA1 Channel1: Periph->Mem, Circular, Half Word,
 *   NVIC: DMA1 Channel1 interrupt,
 *   TIM2: PSC = 0, ARR = 3999 (64 MHz / 4000 = 16 kHz), TRGO = Update,
 *   PA12 (D2): GPIO_Input, Pull-up (tlacidlo proti GND).
 */
#include "audio_port.h"
#include "audio.h"
#include "main.h"

#define BTN_PORT  GPIOA
#define BTN_PIN   LL_GPIO_PIN_12

void audio_port_start(uint16_t *buf, uint32_t len)
{
    /* 1) kalibracia – len pri vypnutom ADC (RM0316, ADC: Calibration) */
    LL_ADC_StartCalibration(ADC1, LL_ADC_SINGLE_ENDED);
    while (LL_ADC_IsCalibrationOnGoing(ADC1));
    LL_mDelay(1);                                   /* par taktov pred ADEN */

    /* 2) zapnutie ADC (ADEN) a cakanie na ADRDY */
    LL_ADC_Enable(ADC1);
    while (!LL_ADC_IsActiveFlag_ADRDY(ADC1));

    /* 3) DMA: register DR -> buf, len vzoriek, prerusenia v polovici a na konci */
    LL_DMA_ConfigAddresses(DMA1, LL_DMA_CHANNEL_1,
            LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA),
            (uint32_t)buf, LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
    LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_1, len);
    LL_DMA_EnableIT_HT(DMA1, LL_DMA_CHANNEL_1);
    LL_DMA_EnableIT_TC(DMA1, LL_DMA_CHANNEL_1);
    LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_1);

    /* 4) ADSTART: pri externom triggri ADC caka na TRGO; 5) spusti casovac */
    LL_ADC_REG_StartConversion(ADC1);
    LL_TIM_EnableCounter(TIM2);
}

void audio_port_dma_irq(void)                       /* z DMA1_Channel1_IRQHandler */
{
    if (LL_DMA_IsActiveFlag_HT1(DMA1)) { LL_DMA_ClearFlag_HT1(DMA1); audio_on_dma(0); }
    if (LL_DMA_IsActiveFlag_TC1(DMA1)) { LL_DMA_ClearFlag_TC1(DMA1); audio_on_dma(1); }
}

uint8_t audio_port_button_raw(void)                 /* pull-up: stlacene = 0 */
{
    return !LL_GPIO_IsInputPinSet(BTN_PORT, BTN_PIN);
}
