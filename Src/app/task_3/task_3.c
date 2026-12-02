#include "task_3.h"
#include "led/led.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

/* Створює задачу третього режиму та повертає її дескриптор. */
HAL_StatusTypeDef task_3_start(LedTaskData* leds, TaskHandle_t* handle) {
    if (leds == NULL || handle == NULL) {
        return HAL_ERROR;
    }

    TaskHandle_t created;
    if (xTaskCreate(task_3_run, "task_3", LED_TASK_STACK_WORDS, leds,
                    tskIDLE_PRIORITY + 1U, &created) != pdPASS) {
        return HAL_ERROR;
    }
    *handle = created;
    return HAL_OK;
}

/* Одночасно вмикає та вимикає всі світлодіоди. */
void task_3_run(void* parameter) {
    LedTaskData* leds = parameter;
    while (1) {
        if (led_write_all(leds, GPIO_PIN_SET) != HAL_OK) {
            printf("[TASK_3] ERROR: Could not turn on LEDs\r\n");
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(LED_PHASE_DURATION_MS));
        if (led_write_all(leds, GPIO_PIN_RESET) != HAL_OK) {
            printf("[TASK_3] ERROR: Could not turn off LEDs\r\n");
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(LED_PHASE_DURATION_MS));
    }
    /* Дескриптор задачі може використовуватися іншими компонентами. */
    while (1) {
        vTaskSuspend(NULL);
    }
}
