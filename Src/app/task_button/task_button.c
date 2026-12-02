#include "task_button.h"
#include <stdio.h>

/* Створює задачу кнопок та повертає її дескриптор. */
HAL_StatusTypeDef task_button_start(ButtonTaskData* data, TaskHandle_t* handle) {
    if (data == NULL || handle == NULL || data->buttons == NULL ||
        data->notification_target == NULL ||
        data->mode_event == 0U || data->confirm_event == 0U ||
        (data->mode_event & data->confirm_event) != 0U ||
        data->mode_button_index >= BTN_MAX_BUTTONS ||
        data->confirm_button_index >= BTN_MAX_BUTTONS ||
        data->buttons->buttons[data->mode_button_index].port == NULL ||
        data->buttons->buttons[data->confirm_button_index].port == NULL) {
        return HAL_ERROR;
    }

    TaskHandle_t created;
    if (xTaskCreate(task_button_run, "buttons", BUTTON_TASK_STACK_WORDS, data,
                    tskIDLE_PRIORITY + 1U, &created) != pdPASS) {
        return HAL_ERROR;
    }
    *handle = created;
    return HAL_OK;
}

/* Опитує кнопки та надсилає налаштовані події отримувачу. */
void task_button_run(void* parameter) {
    ButtonTaskData* data = parameter;
    while (1) {
        uint32_t now_ticks = xTaskGetTickCount();
        uint32_t events = 0;
        bool pressed;
        if (button_read(data->buttons, data->mode_button_index,
                        now_ticks, &pressed) != HAL_OK) {
            printf("[TASK_BUTTON] ERROR: Mode button read failed\r\n");
            break;
        }
        if (pressed) {
            events |= data->mode_event;
        }
        if (button_read(data->buttons, data->confirm_button_index,
                        now_ticks, &pressed) != HAL_OK) {
            printf("[TASK_BUTTON] ERROR: Confirm button read failed\r\n");
            break;
        }
        if (pressed) {
            events |= data->confirm_event;
        }
        if (events != 0U &&
            xTaskNotify(data->notification_target, events, eSetBits) != pdPASS) {
            printf("[TASK_BUTTON] ERROR: Button notification failed\r\n");
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(BUTTON_TASK_PERIOD_MS));
    }
    /* Дескриптор задачі може використовуватися іншими компонентами. */
    while (1) {
        vTaskSuspend(NULL);
    }
}
