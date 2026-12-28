#ifndef SPECTRO_H
#define SPECTRO_H

#include <stdint.h>

#define SPEC_N     512              /* dlzka ramca a FFT */
#define SPEC_BINS  (SPEC_N / 2 + 1) /* 257 frekvencii (0 Hz ... 8 kHz) */

void spectro_frame(const int16_t *in, float *out);

#endif
