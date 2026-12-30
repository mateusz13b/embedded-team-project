/**
 * audio_port.h – hardverova vrstva modulu audio (jedina cast, ktora sa meni
 * pri prenose na iny cip). Implementacia: audio_port_f3.c (STM32F303),
 * audio_port_f4.c (STM32F4, sablona).
 */
#ifndef AUDIO_PORT_H
#define AUDIO_PORT_H

#include <stdint.h>

/* Zapne ADC, nastavi DMA (ADC -> buf, len vzoriek, circular, prerusenia HT a TC)
 * a spusti casovac, ktory spusta ADC 16 000x za sekundu. */
void    audio_port_start(uint16_t *buf, uint32_t len);

/* Volat z obsluhy prerusenia DMA kanala/streamu ADC (stm32xxxx_it.c).
 * Vynuluje priznaky HT/TC a zavola audio_on_dma(). */
void    audio_port_dma_irq(void);

/* Okamzity stav tlacidla: 1 = stlacene. */
uint8_t audio_port_button_raw(void);

#endif /* AUDIO_PORT_H */
