#include "button_manager.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include <string.h>

HAL_StatusTypeDef button_manager_init(ButtonManager* bm) {
    if (bm == NULL) {
        return HAL_ERROR;
    }

    memset(bm, 0, sizeof(ButtonManager));
    bm->button_count = 0;

    printf("[BTN_MGR] Manager initialized, max buttons: %d\r\n", BTN_MAX_BUTTONS);
    return HAL_OK;
}

HAL_StatusTypeDef button_manager_add_button(ButtonManager* bm, GPIO_TypeDef* port, uint16_t pin,
                                            const char* name, uint32_t debounce_ms,
                                            uint8_t* button_index) {
    if (bm == NULL || port == NULL || button_index == NULL) {
        return HAL_ERROR;
    }

    if (bm->button_count >= BTN_MAX_BUTTONS) {
        printf("[BTN_MGR] ERROR: Cannot add button '%s' - max buttons reached\r\n", name);
        return HAL_ERROR;
    }

    uint8_t idx = 0;
    while (idx < BTN_MAX_BUTTONS && bm->buttons[idx].port != NULL) {
        idx++;
    }

    if (idx >= BTN_MAX_BUTTONS) {
        return HAL_ERROR;
    }

    GPIO_InitTypeDef gpio_init = {0};
    gpio_init.Pin = pin;
    gpio_init.Mode = BTN_GPIO_MODE;
    gpio_init.Pull = BTN_GPIO_PULL;
    gpio_init.Speed = BTN_GPIO_SPEED;
    HAL_GPIO_Init(port, &gpio_init);

    bm->buttons[idx].port = port;
    bm->buttons[idx].pin = pin;
    bm->buttons[idx].button_index = idx;
    bm->buttons[idx].debounce_ms = (debounce_ms == 0) ? BTN_DEBOUNCE_MS : debounce_ms;
    bm->buttons[idx].last_change_ticks = 0;
    bm->buttons[idx].raw_pressed = false;
    bm->buttons[idx].pressed_state = false;
    bm->buttons[idx].name = name;

    bm->button_count++;
    *button_index = idx;

    printf("[BTN_MGR] Button '%s' added (index %d, debounce=%lums)\r\n",
           name, idx, (unsigned long)bm->buttons[idx].debounce_ms);
    return HAL_OK;
}

HAL_StatusTypeDef button_manager_remove_button(ButtonManager* bm, uint8_t button_index) {
    if (bm == NULL) {
        return HAL_ERROR;
    }

    if (button_index >= BTN_MAX_BUTTONS || bm->buttons[button_index].port == NULL) {
        return HAL_ERROR;
    }

    ButtonState* button = &bm->buttons[button_index];
    uint16_t pins_to_deinit = button->pin;
    /* Не деініціалізуємо піни, які використовують інші кнопки. */
    for (uint8_t i = 0; i < BTN_MAX_BUTTONS; i++) {
        if (i != button_index && bm->buttons[i].port == button->port) {
            pins_to_deinit &= (uint16_t)~bm->buttons[i].pin;
        }
    }

    if (pins_to_deinit != 0) {
        HAL_GPIO_DeInit(button->port, pins_to_deinit);
    }
    memset(button, 0, sizeof(*button));
    bm->button_count--;
    return HAL_OK;
}

static HAL_StatusTypeDef button_read_with_debounce(ButtonState* btn, uint32_t now_ticks,
                                                   bool* pressed) {
    if (btn == NULL || btn->port == NULL || pressed == NULL) {
        return HAL_ERROR;
    }

    *pressed = false;
    bool is_pressed = HAL_GPIO_ReadPin(btn->port, btn->pin) == BTN_ACTIVE_LEVEL;
    if (is_pressed != btn->raw_pressed) {
        btn->raw_pressed = is_pressed;
        btn->last_change_ticks = now_ticks;
    }

    /* Стан змінюється лише після стабільного сигналу протягом часу антибрязкоту. */
    if (btn->raw_pressed != btn->pressed_state &&
        (uint32_t)(now_ticks - btn->last_change_ticks) >= pdMS_TO_TICKS(btn->debounce_ms)) {
        btn->pressed_state = btn->raw_pressed;
        *pressed = btn->pressed_state;
    }

    return HAL_OK;
}

HAL_StatusTypeDef button_manager_read(ButtonManager* bm, uint8_t button_index,
                                      uint32_t now_ticks, bool* pressed) {
    if (bm == NULL || pressed == NULL) {
        return HAL_ERROR;
    }

    if (button_index >= BTN_MAX_BUTTONS || bm->buttons[button_index].port == NULL) {
        return HAL_ERROR;
    }

    return button_read_with_debounce(&bm->buttons[button_index], now_ticks, pressed);
}
