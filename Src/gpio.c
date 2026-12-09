#include "gpio.h"



static void gpio_set_output(GPIO_TypeDef *port, uint32_t pin){
    port->MODER &= ~(0x3U << (2U * pin));
    port->MODER |=  (0x1U << (2U * pin));
}


void gpio_led_init(void){
    RCC->AHB4ENR |= GPIOAEN;

    volatile uint32_t dummy = RCC->AHB4ENR;

    (void)dummy;

    gpio_set_output(GPIOA, LED_UP_PIN);
    gpio_set_output(GPIOA, LED_DOWN_PIN);
    gpio_set_output(GPIOA, LED_LEFT_PIN);
    gpio_set_output(GPIOA, LED_RIGHT_PIN);
    gpio_set_output(GPIOA, LED_UNDEF_PIN);

    GPIOA->ODR &= ~(LED_UP_MASK | LED_DOWN_MASK | LED_LEFT_MASK |
                    LED_RIGHT_MASK | LED_UNDEF_MASK);
}
