/* spectro.c – vypocet log-spektra jedneho ramca na MCU */
#include "spectro.h"
#include <math.h>

#define PI_F 3.14159265358979f

static float re[SPEC_N];   /* realna cast */
static float im[SPEC_N];   /* imaginarna cast */

/* FFT radix-2 (Cooley-Tukey), in-place, X[k] = sum x[n] e^(-j 2 pi k n / N)
 * – rovnaka definicia ako numpy.fft / tf.signal (bez normalizacie) */
static void fft(float *xr, float *xi, uint32_t n)
{
    /* 1) preusporiadanie podla bitovo obrateneho indexu */
    for (uint32_t i = 1, j = 0; i < n; i++)
    {
        uint32_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j)
        {
            float t = xr[i]; xr[i] = xr[j]; xr[j] = t;
            t = xi[i]; xi[i] = xi[j]; xi[j] = t;
        }
    }
    /* 2) "motylikove" operacie: spajanie FFT dlzky len/2 na dlzku len */
    for (uint32_t len = 2; len <= n; len <<= 1)
    {
        float ang = -2.0f * PI_F / (float)len;
        for (uint32_t k = 0; k < len / 2; k++)
        {
            float wr = cosf(ang * k), wi = sinf(ang * k);   /* e^(-j 2 pi k / len) */
            for (uint32_t i = k; i < n; i += len)
            {
                uint32_t j = i + len / 2;
                float tr = xr[j] * wr - xi[j] * wi;
                float ti = xr[j] * wi + xi[j] * wr;
                xr[j] = xr[i] - tr;  xi[j] = xi[i] - ti;
                xr[i] += tr;         xi[i] += ti;
            }
        }
    }
}

void spectro_frame(const int16_t *in, float *out)
{
    for (uint32_t n = 0; n < SPEC_N; n++)
    {
        float w = 0.5f - 0.5f * cosf(2.0f * PI_F * n / SPEC_N);  /* periodic Hann */
        re[n] = (in[n] / 32768.0f) * w;                           /* int16 -> -1..1, okno */
        im[n] = 0.0f;
    }
    fft(re, im, SPEC_N);
    for (uint32_t k = 0; k < SPEC_BINS; k++)                      /* len 0..N/2 (zvysok je symetricky) */
        out[k] = log1pf(sqrtf(re[k] * re[k] + im[k] * im[k]));
}
