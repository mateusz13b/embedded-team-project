#include "stm32h7xx.h"

#define GPIOAEN		(1U<<0)

#define LED_UP_PIN      1U   /* PA1 - UP */
#define LED_DOWN_PIN    2U   /* PA2 - DOWN */
#define LED_LEFT_PIN    3U   /* PA3 - LEFT */
#define LED_RIGHT_PIN   4U   /* PA4 - RIGHT */
#define LED_UNDEF_PIN   5U   /* PA5 - UNDEFINED */


#define LED_UP_MASK     (1U << LED_UP_PIN)
#define LED_DOWN_MASK   (1U << LED_DOWN_PIN)
#define LED_LEFT_MASK   (1U << LED_LEFT_PIN)
#define LED_RIGHT_MASK  (1U << LED_RIGHT_PIN)
#define LED_UNDEF_MASK  (1U << LED_UNDEF_PIN)


// 4 LEDs for direction and 1 for undefined
// PA1 = UP
// PA2 = DOWN
// PA3 = LEFT
// PA4 = RIGHT
// PA5 = UNDEFINED

static void gpio_set_output(GPIO_TypeDef *port, uint32_t pin);
void gpio_led_init(void);


