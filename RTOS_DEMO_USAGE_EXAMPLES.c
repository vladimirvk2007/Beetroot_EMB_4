// ПРИКЛАД 1: ПОВНЕ ДЕМО
//
// Демо запускається з main_cpp() у src/app/main_app.cpp.
// Задача кнопок надсилає сповіщення менеджеру, який перемикає задачі.

/*
ПРИКЛАД 2: ЗАПУСК МЕНЕДЖЕРА ТА НАДСИЛАННЯ ПОДІЙ

#include "app/task_manager/task_manager.h"

static TaskManagerData manager;

// Конфігурація містить функції створення задач та їхні аргументи.
HAL_StatusTypeDef start_manager(const TaskManagerConfig* config) {
    return task_manager_start(&manager, config);
}

// Подію надсилає задача, що опитує кнопки, після успішного запуску менеджера.
HAL_StatusTypeDef send_button_event(uint32_t event) {
    if (manager.handle == NULL) {
        return HAL_ERROR;
    }
    return xTaskNotify(manager.handle, event, eSetBits) == pdPASS ? HAL_OK : HAL_ERROR;
}
*/

/*
ПРИКЛАД 3: ОБРОБКА КНОПОК ОКРЕМО

#include "main.h"
#include "buttons/button.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

#define BUTTON_TASK_STACK_WORDS 256U
#define BUTTON_READ_PERIOD_MS 10U

static ButtonData buttons;

static void button_task(void* parameter) {
    (void)parameter;
    uint8_t mode_index;
    uint8_t confirm_index;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    if (button_init(&buttons) != HAL_OK ||
        button_add(&buttons, GPIOA, GPIO_PIN_0, "MODE", 0, &mode_index) != HAL_OK ||
        button_add(&buttons, GPIOC, GPIO_PIN_15, "CONFIRM", 0,
                   &confirm_index) != HAL_OK) {
        printf("Button setup failed\r\n");
        vTaskDelete(NULL);
        return;
    }

    for (;;) {
        uint32_t ticks = xTaskGetTickCount();
        bool pressed;
        if (button_read(&buttons, mode_index, ticks, &pressed) != HAL_OK) {
            printf("Mode button read failed\r\n");
        } else if (pressed) {
            printf("Mode button pressed\r\n");
        }
        if (button_read(&buttons, confirm_index, ticks, &pressed) != HAL_OK) {
            printf("Confirm button read failed\r\n");
        } else if (pressed) {
            printf("Confirm button pressed\r\n");
        }
        vTaskDelay(pdMS_TO_TICKS(BUTTON_READ_PERIOD_MS));
    }
}

extern "C" void main_cpp(void) {
    if (xTaskCreate(button_task, "buttons", BUTTON_TASK_STACK_WORDS, NULL,
                    tskIDLE_PRIORITY + 1U, NULL) != pdPASS) {
        printf("Button task creation failed\r\n");
        Error_Handler();
    }
}
*/
