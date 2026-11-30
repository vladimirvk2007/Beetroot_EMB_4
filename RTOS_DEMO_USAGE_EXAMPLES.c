// ПРИКЛАД 1: ПОВНЕ ДЕМО
//
// Демо вже запускається з main_cpp() у src/app/main_app.cpp.

/*
=== ПРИКЛАД 2: ВИКОРИСТАННЯ КОМПОНЕНТІВ ОКРЕМО ===

Якщо ви хочете використовувати компоненти у своєму коді:

#include "main.h"
#include "task_manager/task_manager.h"
#include "buttons/button_manager.h"
#include "led/led_task_manager.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"
#include <stdio.h>

#define EXAMPLE_STACK_WORDS 512U
#define EXAMPLE_BUTTON_PERIOD_MS 10U
#define EXAMPLE_LED_PERIOD_MS 50U
#define EXAMPLE_MODE_QUEUE_LENGTH 1U

// Глобальні змінні
TaskManagerData my_task_mgr;
ButtonManager my_buttons;
uint8_t my_mode_index;
uint8_t my_confirm_index;
LedTaskData my_led_mgr;
QueueHandle_t my_mode_queue;

static void my_control_task(void* param) {
    for (;;) {
        uint32_t ticks = xTaskGetTickCount();

        // Читаємо кнопки
        bool mode_btn;
        bool confirm_btn;
        HAL_StatusTypeDef mode_status = button_manager_read(&my_buttons, my_mode_index, ticks, &mode_btn);
        HAL_StatusTypeDef confirm_status = button_manager_read(&my_buttons, my_confirm_index, ticks, &confirm_btn);

        if (mode_status != HAL_OK) {
            printf("Mode button read failed\r\n");
        } else if (mode_btn) {
            if (task_manager_set_next_mode(&my_task_mgr) != HAL_OK) {
                printf("Mode selection failed\r\n");
            }
        }

        if (confirm_status != HAL_OK) {
            printf("Confirm button read failed\r\n");
        } else if (confirm_btn) {
            if (task_manager_confirm_mode(&my_task_mgr) != HAL_OK ||
                task_manager_process(&my_task_mgr) != HAL_OK) {
                printf("Mode confirmation failed\r\n");
            } else if (my_task_mgr.current_state >= TASK_MGR_STATE_MODE1 &&
                       my_task_mgr.current_state <= TASK_MGR_STATE_MODE3) {
                LedMode mode = (LedMode)my_task_mgr.mode;
                if (xQueueOverwrite(my_mode_queue, &mode) != pdPASS) {
                    printf("Mode queue failed\r\n");
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(EXAMPLE_BUTTON_PERIOD_MS));
    }
}

static void my_led_task(void* param) {
    for (;;) {
        LedMode mode;
        if (xQueueReceive(my_mode_queue, &mode, 0) == pdPASS &&
            led_task_manager_set_mode(&my_led_mgr, mode) != HAL_OK) {
            printf("LED mode change failed\r\n");
        }
        uint32_t ticks = xTaskGetTickCount();
        if (led_task_manager_process(&my_led_mgr, ticks) != HAL_OK) {
            printf("LED update failed\r\n");
        }
        vTaskDelay(pdMS_TO_TICKS(EXAMPLE_LED_PERIOD_MS));
    }
}

extern "C" void main_cpp(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    if (task_manager_init(&my_task_mgr) != HAL_OK ||
        button_manager_init(&my_buttons) != HAL_OK ||
        button_manager_add_button(&my_buttons, GPIOA, GPIO_PIN_0, "MODE", 0, &my_mode_index) != HAL_OK ||
        button_manager_add_button(&my_buttons, GPIOC, GPIO_PIN_15, "CONFIRM", 0, &my_confirm_index) != HAL_OK ||
        led_task_manager_init(&my_led_mgr, GPIOA, GPIO_PIN_1, GPIO_PIN_2, GPIO_PIN_3,
                              LED_MODE_SEQUENTIAL_CYCLE) != HAL_OK) {
        printf("Manager setup failed\r\n");
        return;
    }

    my_mode_queue = xQueueCreate(EXAMPLE_MODE_QUEUE_LENGTH, sizeof(LedMode));
    if (my_mode_queue == NULL ||
        xTaskCreate(my_control_task, "control", EXAMPLE_STACK_WORDS, NULL, tskIDLE_PRIORITY + 1U, NULL) != pdPASS ||
        xTaskCreate(my_led_task, "led", EXAMPLE_STACK_WORDS, NULL, tskIDLE_PRIORITY + 1U, NULL) != pdPASS) {
        printf("Task setup failed\r\n");
        Error_Handler();
    }
}

*/

/*
=== ПРИКЛАД 3: FSM НАЙПРОСТІШОГО ВИКОРИСТАННЯ ===

Якщо вам просто потрібна FSM з трьома LED режимами:

#include "main.h"
#include "led/led_task_manager.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

#define SIMPLE_LED_PERIOD_MS 50U
#define SIMPLE_LED_STACK_WORDS 512U

static LedTaskData led_manager;

static void simple_led_task(void* param) {
    (void)param;

    for (;;) {
        uint32_t ticks = xTaskGetTickCount();
        if (led_task_manager_process(&led_manager, ticks) != HAL_OK) {
            printf("LED update failed\r\n");
        }
        vTaskDelay(pdMS_TO_TICKS(SIMPLE_LED_PERIOD_MS));
    }
}

extern "C" void main_cpp(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    if (led_task_manager_init(&led_manager, GPIOA, GPIO_PIN_1, GPIO_PIN_2, GPIO_PIN_3,
                              LED_MODE_SEQUENTIAL_CYCLE) != HAL_OK ||
        xTaskCreate(simple_led_task, "led", SIMPLE_LED_STACK_WORDS, NULL,
                    tskIDLE_PRIORITY + 1U, NULL) != pdPASS) {
        printf("LED setup failed\r\n");
        Error_Handler();
    }
}

*/

/*
=== ПРИКЛАД 4: ОБРОБКА КНОПОК З АНТИДРЕБІЗКОМ ===

Якщо вам просто потрібна обробка кнопок:

#include "buttons/button_manager.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

ButtonManager buttons;

static void button_task(void* param) {
    uint8_t mode_index;
    uint8_t confirm_index;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    if (button_manager_init(&buttons) != HAL_OK ||
        button_manager_add_button(&buttons, GPIOA, GPIO_PIN_0, "MODE", 0, &mode_index) != HAL_OK ||
        button_manager_add_button(&buttons, GPIOC, GPIO_PIN_15, "CONFIRM", 0, &confirm_index) != HAL_OK) {
        printf("Button setup failed\r\n");
        vTaskDelete(NULL);
        return;
    }

    for (;;) {
        uint32_t ticks = xTaskGetTickCount();

        bool mode_pressed;
        HAL_StatusTypeDef mode_status = button_manager_read(&buttons, mode_index, ticks, &mode_pressed);
        if (mode_status != HAL_OK) {
            printf("Mode button read failed\r\n");
        } else if (mode_pressed) {
            printf("Mode button pressed!\r\n");
        }

        bool confirm_pressed;
        HAL_StatusTypeDef confirm_status = button_manager_read(&buttons, confirm_index, ticks, &confirm_pressed);
        if (confirm_status != HAL_OK) {
            printf("Confirm button read failed\r\n");
        } else if (confirm_pressed) {
            printf("Confirm button pressed!\r\n");
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void main_cpp(void) {
    xTaskCreate(button_task, "buttons", 256, NULL, 4, NULL);
}

*/
