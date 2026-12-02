#include "led.h"
#include <stddef.h>

static HAL_StatusTypeDef led_validate(const LedTaskData* data) {
    if (data == NULL) {
        return HAL_ERROR;
    }

    for (uint8_t i = 0; i < LED_COUNT; i++) {
        uint16_t pin = data->leds[i].pin;
        if (data->leds[i].port == NULL || pin == 0U || (pin & (pin - 1U)) != 0U) {
            return HAL_ERROR;
        }
        for (uint8_t j = 0; j < i; j++) {
            if (data->leds[i].port == data->leds[j].port && pin == data->leds[j].pin) {
                return HAL_ERROR;
            }
        }
    }
    return HAL_OK;
}

/* Керує окремим світлодіодом за його індексом. */
HAL_StatusTypeDef led_write(const LedTaskData* data, uint8_t index, GPIO_PinState state) {
    if (index >= LED_COUNT || led_validate(data) != HAL_OK ||
        (state != GPIO_PIN_SET && state != GPIO_PIN_RESET)) {
        return HAL_ERROR;
    }

    HAL_GPIO_WritePin(data->leds[index].port, data->leds[index].pin, state);
    return HAL_OK;
}

/* Керує кожним портом окремо, об'єднуючи світлодіоди на одному порту. */
HAL_StatusTypeDef led_write_all(const LedTaskData* data, GPIO_PinState state) {
    if (led_validate(data) != HAL_OK ||
        (state != GPIO_PIN_SET && state != GPIO_PIN_RESET)) {
        return HAL_ERROR;
    }

    for (uint8_t i = 0; i < LED_COUNT; i++) {
        uint8_t j = 0;
        while (j < i && data->leds[j].port != data->leds[i].port) {
            j++;
        }
        if (j != i) {
            continue;
        }

        uint16_t pins = 0;
        for (j = i; j < LED_COUNT; j++) {
            if (data->leds[j].port == data->leds[i].port) {
                pins |= data->leds[j].pin;
            }
        }
        HAL_GPIO_WritePin(data->leds[i].port, pins, state);
    }
    return HAL_OK;
}

/* Налаштовує порти та залишає світлодіоди вимкненими. */
HAL_StatusTypeDef led_init(LedTaskData* data) {
    if (led_validate(data) != HAL_OK) {
        return HAL_ERROR;
    }

    GPIO_InitTypeDef gpio_init = {0};
    gpio_init.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_init.Pull = GPIO_NOPULL;
    gpio_init.Speed = GPIO_SPEED_FREQ_LOW;
    for (uint8_t i = 0; i < LED_COUNT; i++) {
        HAL_GPIO_WritePin(data->leds[i].port, data->leds[i].pin, GPIO_PIN_RESET);
        gpio_init.Pin = data->leds[i].pin;
        HAL_GPIO_Init(data->leds[i].port, &gpio_init);
    }
    return HAL_OK;
}
