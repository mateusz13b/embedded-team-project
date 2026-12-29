#include "arrow.h"

/* Sizes are in half pixels, so that the picture is exactly centred on an even-sized screen. */
#define HALF_LENGTH      200  /* the arrow is 200 pixels long */
#define SHAFT_HALF_WIDTH 70   /* the shaft is 70 pixels wide */

#define FACE_RADIUS      200
#define EYE_X            70
#define EYE_Y            (-60)
#define EYE_RADIUS       24
#define MOUTH_Y          130  /* centre of the circle whose top is the mouth */
#define MOUTH_INNER      72
#define MOUTH_OUTER      92
#define MOUTH_END_Y      90   /* the mouth corners */

/* along: distance from the centre towards the tip; across: distance to the side. */
static int is_arrow(int along, int across)
{
    if (across < 0) across = -across;
    if (along >= 0) return across <= HALF_LENGTH - along;             /* head */
    return along >= -HALF_LENGTH && across <= SHAFT_HALF_WIDTH;       /* shaft */
}

static int in_circle(int dx, int dy, int radius)
{
    return dx * dx + dy * dy <= radius * radius;
}

/* The eyes and the mouth are left in the background colour. */
static int is_sad_face(int dx, int dy)
{
    if (dx < 0) dx = -dx;                                             /* both halves are the same */
    if (!in_circle(dx, dy, FACE_RADIUS)) return 0;
    if (in_circle(dx - EYE_X, dy - EYE_Y, EYE_RADIUS)) return 0;
    if (dy <= MOUTH_END_Y && in_circle(dx, dy - MOUTH_Y, MOUTH_OUTER)
        && !in_circle(dx, dy - MOUTH_Y, MOUTH_INNER)) return 0;
    return 1;
}

void arrow_draw(uint16_t *framebuffer, int command)
{
    const uint16_t color = (command == COMMAND_UNKNOWN) ? FACE_COLOR : ARROW_COLOR;

    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            int dx = 2 * x - (LCD_WIDTH - 1);
            int dy = 2 * y - (LCD_HEIGHT - 1);   /* grows downwards */
            int on;

            switch (command)
            {
                case COMMAND_FORWARD:  on = is_arrow(-dy, dx); break;
                case COMMAND_BACKWARD: on = is_arrow(dy, dx);  break;
                case COMMAND_LEFT:     on = is_arrow(-dx, dy); break;
                case COMMAND_RIGHT:    on = is_arrow(dx, dy);  break;
                case COMMAND_UNKNOWN:  on = is_sad_face(dx, dy); break;
                default:               on = 0;                 break;
            }
            framebuffer[y * LCD_WIDTH + x] = on ? color : BACKGROUND_COLOR;
        }
    }
}
