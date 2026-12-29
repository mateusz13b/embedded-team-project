/**
 * audio.c – logika snimania zvuku (nezavisi od cipu, pozri audio.h)
 */
#include "audio.h"
#include "audio_port.h"

#define BUF_LEN             (2u * AUDIO_BLOCK)  /* dvojity buffer: 2 x 256 vzoriek  */
#define BTN_RELEASE_BLOCKS  4u                  /* ~64 ms uvolnene = zakmity skoncili */

static uint16_t adc_buf[BUF_LEN];          /* sem zapisuje DMA (surove 12-bit ADC)   */
static int16_t  pcm[AUDIO_BLOCK];          /* prevedeny blok pre aplikaciu           */
static volatile uint8_t  ready[2];         /* 1 = polovica [0]/[1] je plna (z DMA)   */
static volatile uint32_t overruns;         /* polovica sa naplnila znova, kym CPU nespracoval */
static uint16_t dc_offset;
static uint8_t  released_cnt, armed, btn_event;

void audio_on_dma(uint8_t half)            /* volane z prerusenia DMA */
{
    if (ready[half]) overruns++;
    ready[half] = 1;
}

void audio_init(void)
{
    audio_port_start(adc_buf, BUF_LEN);

    /* DC offset = priemer prveho plneho bufferu (priemer zvuku je 0,
     * takze priemer vzoriek = jednosmerna zlozka ~1,25 V z MAX9814) */
    while (!ready[1]);
    uint32_t sum = 0;
    for (uint32_t i = 0; i < BUF_LEN; i++) sum += adc_buf[i];
    dc_offset = (uint16_t)(sum / BUF_LEN);

    ready[0] = ready[1] = 0;
    overruns = 0;
}

static void update_button(void)            /* raz za blok = kazdych 16 ms */
{
    if (!audio_port_button_raw())
    {
        if (released_cnt < BTN_RELEASE_BLOCKS) released_cnt++;
        else armed = 1;
    }
    else
    {
        released_cnt = 0;
        if (armed) { btn_event = 1; armed = 0; }
    }
}

const int16_t *audio_poll(void)
{
    const uint16_t *src;

    if (ready[0])      { ready[0] = 0; src = &adc_buf[0]; }            /* HT: 1. polovica */
    else if (ready[1]) { ready[1] = 0; src = &adc_buf[AUDIO_BLOCK]; }  /* TC: 2. polovica */
    else return 0;

    /* 12-bit ADC -> int16: odcitanie offsetu, x16 (12 -> 16 bit), saturacia.
     * x16 namiesto << 4: posun zaporneho cisla vlavo je v C nedefinovany. */
    for (uint32_t i = 0; i < AUDIO_BLOCK; i++)
    {
        int32_t s = ((int32_t)src[i] - dc_offset) * 16;
        if (s > 32767)  s = 32767;
        if (s < -32768) s = -32768;
        pcm[i] = (int16_t)s;
    }

    update_button();
    return pcm;
}

uint8_t audio_button_pressed(void)
{
    uint8_t e = btn_event;
    btn_event = 0;
    return e;
}

uint32_t audio_overruns(void)  { return overruns; }
uint16_t audio_dc_offset(void) { return dc_offset; }
