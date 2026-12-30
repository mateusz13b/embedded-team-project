#include "audio_port.h"
#include "audio.h"
#include "main.h"

void audio_port_start(uint16_t *buf, uint32_t len)
{
    (void)buf;
    (void)len;
#if AUDIO_PORT_SIM_DMA
    /* Эмулируем заполнение обеих половин буфера, чтобы audio_init() прошёл */
    audio_on_dma(0);
    audio_on_dma(1);
#else
    /* TODO H745: запустить ADC/SAI + DMA circular (16 kHz) с HT/TC коллбэками */
#endif
}

void audio_port_dma_irq(void)
{

}

uint8_t audio_port_button_raw(void)
{

    return 0U;
}
