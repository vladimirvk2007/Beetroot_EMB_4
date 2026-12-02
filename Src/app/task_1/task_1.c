#include "task_1.h"
#include "led/led.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

/* Створює задачу першого режиму та повертає її дескриптор. */
HAL_StatusTypeDef task_1_start(LedTaskData* leds, TaskHandle_t* handle) {
    if (leds == NULL || handle == NULL) {
        return HAL_ERROR;
    }

    TaskHandle_t created;
    if (xTaskCreate(task_1_run, "task_1", LED_TASK_STACK_WORDS, leds,
                    tskIDLE_PRIORITY + 1U, &created) != pdPASS) {
        return HAL_ERROR;
    }
    *handle = created;
    return HAL_OK;
}

/* Послідовно вмикає по одному світлодіоду. */
void task_1_run(void* parameter) {
    LedTaskData* leds = parameter;
    while (1) {
        if (led_write(leds, LED_INDEX_A, GPIO_PIN_SET) != HAL_OK) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(LED_PHASE_DURATION_MS));
        if (led_write(leds, LED_INDEX_A, GPIO_PIN_RESET) != HAL_OK) {
            break;
        }

        if (led_write(leds, LED_INDEX_B, GPIO_PIN_SET) != HAL_OK) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(LED_PHASE_DURATION_MS));
        if (led_write(leds, LED_INDEX_B, GPIO_PIN_RESET) != HAL_OK) {
            break;
        }

        if (led_write(leds, LED_INDEX_C, GPIO_PIN_SET) != HAL_OK) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(LED_PHASE_DURATION_MS));
        if (led_write(leds, LED_INDEX_C, GPIO_PIN_RESET) != HAL_OK) {
            break;
        }
    }
    printf("[TASK_1] ERROR: Could not write LED\r\n");
    /* Дескриптор задачі може використовуватися іншими компонентами. */
    while (1) {
        vTaskSuspend(NULL);
    }
}
