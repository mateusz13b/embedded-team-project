/* spectro.h – log-spektrum jedneho ramca (Hann -> FFT 512 -> |X| -> log1p)
 * Parametre podla notebooku timu (vetva NN-part, make_features):
 *   frame_length = 512, fft_length = 512, periodic Hann,
 *   nenormalizovana FFT, vstup = int16 / 32768, vystup log1p(|FFT|), 257 hodnot
 */
#ifndef SPECTRO_H
#define SPECTRO_H

#include <stdint.h>

#define SPEC_N     512              /* dlzka ramca a FFT */
#define SPEC_BINS  (SPEC_N / 2 + 1) /* 257 frekvencii (0 Hz ... 8 kHz) */

void spectro_frame(const int16_t *in, float *out);

#endif
