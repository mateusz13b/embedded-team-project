/* Direction arrows and a sad face for the 480x272 LCD of the STM32H745I-DISCO. */
#ifndef ARROW_H
#define ARROW_H

#include <stdint.h>

#define LCD_WIDTH  480
#define LCD_HEIGHT 272

/* RGB565 colours */
#define ARROW_COLOR      0x07E0u  /* green */
#define FACE_COLOR       0xFFE0u  /* yellow */
#define BACKGROUND_COLOR 0x0000u  /* black */

/* Same order as the outputs of the neural network. */
enum {
    COMMAND_FORWARD  = 0,  /* dopredu, up */
    COMMAND_BACKWARD = 1,  /* dozadu, down */
    COMMAND_LEFT     = 2,  /* vlavo */
    COMMAND_RIGHT    = 3,  /* vpravo */
    COMMAND_UNKNOWN  = 4   /* sad face */
};

/* Redraws the whole screen: an arrow for commands 0-3, a sad face for
 * COMMAND_UNKNOWN, an empty screen for any other value.
 * framebuffer: LCD_WIDTH * LCD_HEIGHT pixels in RGB565, row by row, without gaps.
 * With the Cortex-M7 data cache on, clean the cache for the framebuffer after this call. */
void arrow_draw(uint16_t *framebuffer, int command);

#endif
