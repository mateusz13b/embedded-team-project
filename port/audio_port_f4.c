/**
 * audio_port_f4.c – SABLONA hardverovej casti modulu audio pre STM32F4
 *                   (NUCLEO-F411RE). Prelozene s LL kniznicou F4, na doske
 *                   NEOTESTOVANE – overit podla README (Integracia, krok 4).
 *
 * Pouzitie: skopirovat do Core/Src/ projektu F4 (namiesto audio_port_f3.c).
 *
 * Nastavenia v CubeMX (.ioc) projektu F4:
 *   ADC1: IN0 (PA0 = A0 na NUCLEO-F411RE), 12 bit, Right alignment,
 *         External Trigger Conversion Source = Timer 2 Trigger Out event,
 *         Trigger edge = Rising, Continuous mode = Disabled,
 *         DMA Continuous Requests = Enabled, Sampling Time = 84 cyklov
 *         (F4 nema 61.5; najblizsie vyssie s rezervou je 84),
 *         ADC clock = PCLK2/4 (max 36 MHz).
 *   DMA:  ADC1 -> DMA2 Stream 0 (Channel 0), Peripheral to Memory,
 *         Mode = Circular, Data Width = Half Word / Half Word, Memory increment.
 *   NVIC: DMA2 stream0 global interrupt = Enabled.
 *   TIM2: Internal clock, Prescaler = 0, Counter Period (ARR) = f_TIM/16000 - 1,
 *         Trigger Output (TRGO) = Update Event.
 *         f_TIM = "APB1 Timer clocks" v Clock Configuration, napr.:
 *           84 MHz  -> ARR = 5249,   100 MHz -> ARR = 6249.
 *   Tlacidlo: modre tlacidlo B1 na NUCLEO-F411RE = PC13 (GPIO_Input,
 *         na doske ma externy pull-up, stlacene = 0) – netreba breadboard.
 *
 * V stm32f4xx_it.c v DMA2_Stream0_IRQHandler zavolat audio_port_dma_irq();
 */
#include "audio_port.h"
#include "audio.h"
#include "main.h"

#define BTN_PORT  GPIOC
#define BTN_PIN   LL_GPIO_PIN_13

void audio_port_start(uint16_t *buf, uint32_t len)
{
    /* 1) DMA: register DR -> buf, len vzoriek, prerusenia v polovici a na konci */
    LL_DMA_ConfigAddresses(DMA2, LL_DMA_STREAM_0,
            LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA),
            (uint32_t)buf, LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
    LL_DMA_SetDataLength(DMA2, LL_DMA_STREAM_0, len);
    LL_DMA_EnableIT_HT(DMA2, LL_DMA_STREAM_0);
    LL_DMA_EnableIT_TC(DMA2, LL_DMA_STREAM_0);
    LL_DMA_EnableStream(DMA2, LL_DMA_STREAM_0);

    /* 2) zapnutie ADC (ADON). F4 NEMA kalibraciu ako F3 (ziadne ADCAL).
     *    Po zapnuti treba pockat tSTAB (par us) – 1 ms s rezervou. */
    LL_ADC_Enable(ADC1);
    LL_mDelay(1);

    /* 3) povolenie externeho triggra (EXTEN = rising): ADC caka na TRGO z TIM2 */
    LL_ADC_REG_StartConversionExtTrig(ADC1, LL_ADC_REG_TRIG_EXT_RISING);

    /* 4) spusti casovac -> 16 000 prevodov za sekundu */
    LL_TIM_EnableCounter(TIM2);
}

void audio_port_dma_irq(void)                        /* z DMA2_Stream0_IRQHandler */
{
    if (LL_DMA_IsActiveFlag_HT0(DMA2)) { LL_DMA_ClearFlag_HT0(DMA2); audio_on_dma(0); }
    if (LL_DMA_IsActiveFlag_TC0(DMA2)) { LL_DMA_ClearFlag_TC0(DMA2); audio_on_dma(1); }
}

uint8_t audio_port_button_raw(void)                  /* B1: stlacene = 0 */
{
    return !LL_GPIO_IsInputPinSet(BTN_PORT, BTN_PIN);
}
