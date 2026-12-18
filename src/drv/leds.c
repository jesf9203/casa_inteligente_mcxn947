#include "drv/leds.h"

#include "board.h"
#include "fsl_gpio.h"

/* Niveles de salida: el LED se enciende con 0. */
#define LED_LEVEL_ON   0U
#define LED_LEVEL_OFF  1U

static GPIO_Type *const s_led_gpio[LED_COLOR_COUNT] = {
    [LED_COLOR_RED]   = BOARD_LED_RED_GPIO,
    [LED_COLOR_GREEN] = BOARD_LED_GREEN_GPIO,
    [LED_COLOR_BLUE]  = BOARD_LED_BLUE_GPIO,
};

static const uint32_t s_led_pin[LED_COLOR_COUNT] = {
    [LED_COLOR_RED]   = BOARD_LED_RED_PIN,
    [LED_COLOR_GREEN] = BOARD_LED_GREEN_PIN,
    [LED_COLOR_BLUE]  = BOARD_LED_BLUE_PIN,
};

void leds_init(void)
{
    /* GPIO_PinInit habilita el reloj y libera el reset del GPIO; el pin
     * arranca en alto (apagado) antes de pasar a salida. */
    const gpio_pin_config_t cfg = {
        .pinDirection = kGPIO_DigitalOutput,
        .outputLogic  = LED_LEVEL_OFF,
    };

    for (uint32_t i = 0U; i < (uint32_t)LED_COLOR_COUNT; i++) {
        GPIO_PinInit(s_led_gpio[i], s_led_pin[i], &cfg);
    }
}

void leds_set(led_color_t color, bool on)
{
    if ((uint32_t)color >= (uint32_t)LED_COLOR_COUNT) {
        return;
    }
    GPIO_PinWrite(s_led_gpio[color], s_led_pin[color], on ? LED_LEVEL_ON : LED_LEVEL_OFF);
}

void leds_all_off(void)
{
    for (uint32_t i = 0U; i < (uint32_t)LED_COLOR_COUNT; i++) {
        leds_set((led_color_t)i, false);
    }
}

void leds_show_only(led_color_t color)
{
    /* Primero apagar los otros dos, luego encender: así nunca coinciden dos
     * encendidos ni siquiera un instante. El pedido no se apaga si ya estaba
     * encendido (re-ocupar la misma habitación no parpadea). */
    for (uint32_t i = 0U; i < (uint32_t)LED_COLOR_COUNT; i++) {
        if (i != (uint32_t)color) {
            leds_set((led_color_t)i, false);
        }
    }
    leds_set(color, true);
}
