#include <stdio.h>
#include "main.h"
#include "buttons/button_manager.h"
#include "led/led_task_manager.h"
#include "task_manager/task_manager.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#define DEMO_STACK_WORDS              512U
#define DEMO_LED_PERIOD_MS            50U
#define DEMO_BUTTON_PERIOD_MS         10U
#define DEMO_HEARTBEAT_PERIOD_MS      5000U
#define DEMO_MODE_QUEUE_LENGTH        1U
#define DEMO_LED_PORT                 GPIOA
#define DEMO_LED_A_PIN                GPIO_PIN_1
#define DEMO_LED_B_PIN                GPIO_PIN_2
#define DEMO_LED_C_PIN                GPIO_PIN_3
#define DEMO_BUTTON_MODE_PORT         GPIOA
#define DEMO_BUTTON_MODE_PIN          GPIO_PIN_0
#define DEMO_BUTTON_CONFIRM_PORT      GPIOC
#define DEMO_BUTTON_CONFIRM_PIN       GPIO_PIN_15

static ButtonManager button_manager;
static TaskManagerData task_manager;
static LedTaskData led_manager;
static uint8_t mode_button_index;
static uint8_t confirm_button_index;
/* Черга передає останній підтверджений режим задачі керування світлодіодами. */
static QueueHandle_t mode_queue;

/* Застосовує підтверджені режими та періодично оновлює світлодіоди. */
static void led_control_task(void* parameter) {
    (void)parameter;

    for (;;) {
        LedMode mode;
        if (xQueueReceive(mode_queue, &mode, 0) == pdPASS &&
            led_task_manager_set_mode(&led_manager, mode) != HAL_OK) {
            printf("[DEMO] ERROR: LED mode change failed\r\n");
        }
        if (led_task_manager_process(&led_manager, xTaskGetTickCount()) != HAL_OK) {
            printf("[DEMO] ERROR: LED update failed\r\n");
        }
        vTaskDelay(pdMS_TO_TICKS(DEMO_LED_PERIOD_MS));
    }
}

/* Опитує кнопки, керує вибором режиму та передає підтверджений режим у чергу. */
static void button_control_task(void* parameter) {
    (void)parameter;

    for (;;) {
        uint32_t now_ticks = xTaskGetTickCount();
        bool pressed;
        HAL_StatusTypeDef status = button_manager_read(&button_manager, mode_button_index,
                                                        now_ticks, &pressed);
        if (status != HAL_OK) {
            printf("[DEMO] ERROR: Mode button read failed: %d\r\n", (int)status);
        } else if (pressed && task_manager_set_next_mode(&task_manager) != HAL_OK) {
            printf("[DEMO] ERROR: Mode selection failed\r\n");
        }

        status = button_manager_read(&button_manager, confirm_button_index, now_ticks, &pressed);
        if (status != HAL_OK) {
            printf("[DEMO] ERROR: Confirm button read failed: %d\r\n", (int)status);
        } else if (pressed) {
            if (task_manager_confirm_mode(&task_manager) != HAL_OK ||
                task_manager_process(&task_manager) != HAL_OK) {
                printf("[DEMO] ERROR: Mode confirmation failed\r\n");
            } else {
                LedMode mode;
                bool selected = true;
                switch (task_manager.current_state) {
                    case TASK_MGR_STATE_MODE1:
                        mode = LED_MODE_SEQUENTIAL_CYCLE;
                        break;
                    case TASK_MGR_STATE_MODE2:
                        mode = LED_MODE_SEQUENTIAL_TOGETHER;
                        break;
                    case TASK_MGR_STATE_MODE3:
                        mode = LED_MODE_BLINK_TOGETHER;
                        break;
                    default:
                        selected = false;
                        break;
                }
                if (selected && xQueueOverwrite(mode_queue, &mode) != pdPASS) {
                    printf("[DEMO] ERROR: Could not queue LED mode\r\n");
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(DEMO_BUTTON_PERIOD_MS));
    }
}

/* Періодично повідомляє про роботу демо. */
static void heartbeat_task(void* parameter) {
    (void)parameter;

    for (;;) {
        printf("[HEARTBEAT] demo running\r\n");
        vTaskDelay(pdMS_TO_TICKS(DEMO_HEARTBEAT_PERIOD_MS));
    }
}

/* Ініціалізує компоненти демо та створює чергу й задачі FreeRTOS. */
extern "C" void main_cpp(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    if (task_manager_init(&task_manager) != HAL_OK ||
        button_manager_init(&button_manager) != HAL_OK ||
        button_manager_add_button(&button_manager, DEMO_BUTTON_MODE_PORT, DEMO_BUTTON_MODE_PIN,
                                  "MODE", 0, &mode_button_index) != HAL_OK ||
        button_manager_add_button(&button_manager, DEMO_BUTTON_CONFIRM_PORT, DEMO_BUTTON_CONFIRM_PIN,
                                  "CONFIRM", 0, &confirm_button_index) != HAL_OK ||
        led_task_manager_init(&led_manager, DEMO_LED_PORT, DEMO_LED_A_PIN, DEMO_LED_B_PIN,
                              DEMO_LED_C_PIN, LED_MODE_SEQUENTIAL_CYCLE) != HAL_OK) {
        printf("[DEMO] ERROR: Initialization failed\r\n");
        Error_Handler();
        return;
    }

    mode_queue = xQueueCreate(DEMO_MODE_QUEUE_LENGTH, sizeof(LedMode));
    if (mode_queue == NULL) {
        printf("[DEMO] ERROR: Mode queue creation failed\r\n");
        Error_Handler();
        return;
    }

    /* Усі задачі демо мають однаковий пріоритет, на одиницю вищий за задачу простою. */
    if (xTaskCreate(led_control_task, "led_control", DEMO_STACK_WORDS, NULL,
                    tskIDLE_PRIORITY + 1U, NULL) != pdPASS ||
        xTaskCreate(button_control_task, "button_control", DEMO_STACK_WORDS, NULL,
                    tskIDLE_PRIORITY + 1U, NULL) != pdPASS ||
        xTaskCreate(heartbeat_task, "heartbeat", DEMO_STACK_WORDS, NULL,
                    tskIDLE_PRIORITY + 1U, NULL) != pdPASS) {
        printf("[DEMO] ERROR: Task creation failed\r\n");
        Error_Handler();
    }
}
