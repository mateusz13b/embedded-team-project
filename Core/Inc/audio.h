/**
 * audio.h – snimanie zvuku pre rozpoznavanie hlasovych povelov
 *
 * Retaz: mikrofon MAX9814 -> ADC (spustany casovacom 16 kHz) -> DMA (circular,
 * dvojity buffer) -> odcitanie DC offsetu -> int16.
 *
 * Toto rozhranie NEZAVISI od cipu. Vsetko, co zavisi od hardveru (ADC, DMA,
 * casovac, tlacidlo), je v subore audio_port_<cip>.c (rozhranie audio_port.h).
 *
 * Vystupny format = format datasetu a notebooku NN-part:
 *   16 kHz, mono, int16 (ticho = 0, rozsah -32768..32767; notebook deli 32768)
 *
 * Pouzitie:
 *   audio_init();                       // raz, po MX_..._Init()
 *   while (1) {
 *       const int16_t *blk = audio_poll();   // 256 novych vzoriek alebo NULL
 *       if (blk) { ... spracuj AUDIO_BLOCK vzoriek ... }
 *   }
 * Blok treba spracovat do 16 ms (potom ho DMA prepise); ak to CPU nestihne,
 * zvysi sa audio_overruns().
 */
#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

#define AUDIO_SAMPLE_RATE  16000u   /* Hz, nastavene casovacom v CubeMX           */
#define AUDIO_BLOCK        256u     /* vzoriek v jednom bloku = 16 ms             */

/* Spusti ADC, DMA a casovac a zmeria DC offset mikrofonu (trva ~32 ms). */
void           audio_init(void);

/* Vrati ukazovatel na novy blok AUDIO_BLOCK vzoriek int16, alebo NULL, ak
 * novy blok este nie je. Data su platne do dalsieho volania audio_poll(). */
const int16_t *audio_poll(void);

/* 1 = nove stlacenie tlacidla (zakmity odfiltrovane), raz na jedno stlacenie.
 * Tlacidlo sa vyhodnocuje v audio_poll() – raz za blok (16 ms). */
uint8_t        audio_button_pressed(void);

/* Pocet stratenych blokov (CPU nestihol spracovat blok do 16 ms). Ma byt 0. */
uint32_t       audio_overruns(void);

/* Zmerany DC offset (surova hodnota ADC, ~1500 pre MAX9814 pri 3,3 V). */
uint16_t       audio_dc_offset(void);

/* Volane z prerusenia DMA v audio_port_<cip>.c: half = 0 -> 1. polovica (HT),
 * half = 1 -> 2. polovica (TC). Aplikacia ju nevola. */
void           audio_on_dma(uint8_t half);

#endif /* AUDIO_H */
