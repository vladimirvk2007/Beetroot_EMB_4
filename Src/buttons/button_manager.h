#ifndef BUTTON_MANAGER_H
#define BUTTON_MANAGER_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f4xx_hal.h"

#define BTN_DEBOUNCE_MS         20
#define BTN_GPIO_MODE           GPIO_MODE_INPUT
#define BTN_GPIO_PULL           GPIO_PULLUP
#define BTN_GPIO_SPEED          GPIO_SPEED_FREQ_LOW
#define BTN_ACTIVE_LEVEL        GPIO_PIN_RESET
#define BTN_MAX_BUTTONS         8

typedef struct {
    GPIO_TypeDef* port;
    uint16_t pin;
    uint8_t button_index;
    uint32_t debounce_ms;
    uint32_t last_change_ticks;
    bool raw_pressed;
    bool pressed_state;
    const char* name;
} ButtonState;

typedef struct {
    ButtonState buttons[BTN_MAX_BUTTONS];
    uint8_t button_count;
} ButtonManager;

#ifdef __cplusplus
extern "C" {
#endif

HAL_StatusTypeDef button_manager_init(ButtonManager* bm);
/* Індекс записується лише при успіху; рядок name має існувати до видалення кнопки. */
HAL_StatusTypeDef button_manager_add_button(ButtonManager* bm, GPIO_TypeDef* port, uint16_t pin,
                                            const char* name, uint32_t debounce_ms,
                                            uint8_t* button_index);
/* Індекси інших кнопок не змінюються; звільнений індекс може бути використаний знову. */
HAL_StatusTypeDef button_manager_remove_button(ButtonManager* bm, uint8_t button_index);
/* pressed дорівнює true лише один раз на підтверджене натискання; час задається в тактах. */
HAL_StatusTypeDef button_manager_read(ButtonManager* bm, uint8_t button_index,
                                      uint32_t now_ticks, bool* pressed);

#ifdef __cplusplus
}
#endif

#endif // BUTTON_MANAGER_H
