#include "led_task_manager.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stddef.h>

static uint16_t led_pins(const LedTaskData* data) {
    return data->pins[0] | data->pins[1] | data->pins[2];
}

HAL_StatusTypeDef led_task_manager_all_off(LedTaskData* data) {
    if (data == NULL || data->port == NULL) {
        return HAL_ERROR;
    }

    HAL_GPIO_WritePin(data->port, led_pins(data), GPIO_PIN_RESET);
    return HAL_OK;
}

HAL_StatusTypeDef led_task_manager_set_mode(LedTaskData* data, LedMode mode) {
    if (data == NULL || data->port == NULL ||
        mode < LED_MODE_SEQUENTIAL_CYCLE || mode > LED_MODE_BLINK_TOGETHER) {
        return HAL_ERROR;
    }

    HAL_GPIO_WritePin(data->port, led_pins(data), GPIO_PIN_RESET);
    data->mode = mode;
    data->phase = 0;
    data->cycle_start_ticks = xTaskGetTickCount();
    HAL_GPIO_WritePin(data->port,
                      mode == LED_MODE_BLINK_TOGETHER ? led_pins(data) : data->pins[0],
                      GPIO_PIN_SET);
    return HAL_OK;
}

HAL_StatusTypeDef led_task_manager_init(LedTaskData* data, GPIO_TypeDef* port,
                                        uint16_t pin_a, uint16_t pin_b, uint16_t pin_c,
                                        LedMode mode) {
    if (data == NULL || port == NULL ||
        mode < LED_MODE_SEQUENTIAL_CYCLE || mode > LED_MODE_BLINK_TOGETHER) {
        return HAL_ERROR;
    }

    data->port = port;
    data->pins[0] = pin_a;
    data->pins[1] = pin_b;
    data->pins[2] = pin_c;

    HAL_GPIO_WritePin(port, led_pins(data), GPIO_PIN_RESET);
    GPIO_InitTypeDef gpio_init = {0};
    gpio_init.Pin = led_pins(data);
    gpio_init.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_init.Pull = GPIO_NOPULL;
    gpio_init.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port, &gpio_init);

    return led_task_manager_set_mode(data, mode);
}

HAL_StatusTypeDef led_task_manager_process(LedTaskData* data, uint32_t now_ticks) {
    if (data == NULL || data->port == NULL ||
        data->mode < LED_MODE_SEQUENTIAL_CYCLE || data->mode > LED_MODE_BLINK_TOGETHER) {
        return HAL_ERROR;
    }

    if ((uint32_t)(now_ticks - data->cycle_start_ticks) < pdMS_TO_TICKS(LED_PHASE_DURATION_MS)) {
        return HAL_OK;
    }
    data->cycle_start_ticks = now_ticks;

    switch (data->mode) {
        case LED_MODE_SEQUENTIAL_CYCLE:
            data->phase = (data->phase + 1U) % LED_COUNT;
            HAL_GPIO_WritePin(data->port, led_pins(data), GPIO_PIN_RESET);
            HAL_GPIO_WritePin(data->port, data->pins[data->phase], GPIO_PIN_SET);
            break;
        case LED_MODE_SEQUENTIAL_TOGETHER:
            /* Додаткова фаза залишає всі світлодіоди вимкненими перед новим циклом. */
            data->phase = (data->phase + 1U) % (LED_COUNT + 1U);
            if (data->phase == LED_COUNT) {
                HAL_GPIO_WritePin(data->port, led_pins(data), GPIO_PIN_RESET);
            } else {
                HAL_GPIO_WritePin(data->port, data->pins[data->phase], GPIO_PIN_SET);
            }
            break;
        case LED_MODE_BLINK_TOGETHER:
            data->phase = !data->phase;
            HAL_GPIO_WritePin(data->port, led_pins(data),
                              data->phase ? GPIO_PIN_RESET : GPIO_PIN_SET);
            break;
        default:
            return HAL_ERROR;
    }
    return HAL_OK;
}
