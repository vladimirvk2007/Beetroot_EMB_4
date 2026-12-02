#include <stdio.h>
#include "main.h"
#include "buttons/button.h"
#include "led/led.h"
#include "task_manager/task_manager.h"
#include "task_1/task_1.h"
#include "task_2/task_2.h"
#include "task_3/task_3.h"
#include "task_button/task_button.h"
#include "FreeRTOS.h"
#include "task.h"

#define DEMO_LED_A_PORT               GPIOA
#define DEMO_LED_A_PIN                GPIO_PIN_1
#define DEMO_LED_B_PORT               GPIOA
#define DEMO_LED_B_PIN                GPIO_PIN_2
#define DEMO_LED_C_PORT               GPIOA
#define DEMO_LED_C_PIN                GPIO_PIN_3
#define DEMO_BUTTON_MODE_PORT         GPIOA
#define DEMO_BUTTON_MODE_PIN          GPIO_PIN_0
#define DEMO_BUTTON_CONFIRM_PORT      GPIOC
#define DEMO_BUTTON_CONFIRM_PIN       GPIO_PIN_15

static ButtonData buttons;
static TaskManagerData task_manager;
static LedTaskData led_data = {{
    {DEMO_LED_A_PORT, DEMO_LED_A_PIN},
    {DEMO_LED_B_PORT, DEMO_LED_B_PIN},
    {DEMO_LED_C_PORT, DEMO_LED_C_PIN}
}};
static uint8_t mode_button_index;
static uint8_t confirm_button_index;
static ButtonTaskData button_task_data;

/* Передає дані першому режиму. */
static HAL_StatusTypeDef start_mode_1(void* parameter, TaskHandle_t manager,
                                      TaskHandle_t* handle) {
    (void)manager;
    return task_1_start(static_cast<LedTaskData*>(parameter), handle);
}

/* Передає дані другому режиму. */
static HAL_StatusTypeDef start_mode_2(void* parameter, TaskHandle_t manager,
                                      TaskHandle_t* handle) {
    (void)manager;
    return task_2_start(static_cast<LedTaskData*>(parameter), handle);
}

/* Передає дані третьому режиму. */
static HAL_StatusTypeDef start_mode_3(void* parameter, TaskHandle_t manager,
                                      TaskHandle_t* handle) {
    (void)manager;
    return task_3_start(static_cast<LedTaskData*>(parameter), handle);
}

/* Передає задачі кнопок дескриптор менеджера. */
static HAL_StatusTypeDef start_buttons(void* parameter, TaskHandle_t manager,
                                       TaskHandle_t* handle) {
    if (parameter == NULL) {
        return HAL_ERROR;
    }
    ButtonTaskData* data = static_cast<ButtonTaskData*>(parameter);
    data->notification_target = manager;
    return task_button_start(data, handle);
}

/* Ініціалізує компоненти та запускає менеджер задач. */
extern "C" void main_cpp(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    if (button_init(&buttons) != HAL_OK ||
        button_add(&buttons, DEMO_BUTTON_MODE_PORT, DEMO_BUTTON_MODE_PIN,
                   "MODE", 0, &mode_button_index) != HAL_OK ||
        button_add(&buttons, DEMO_BUTTON_CONFIRM_PORT, DEMO_BUTTON_CONFIRM_PIN,
                   "CONFIRM", 0, &confirm_button_index) != HAL_OK ||
        led_init(&led_data) != HAL_OK) {
        printf("[DEMO] ERROR: Initialization failed\r\n");
        Error_Handler();
        return;
    }

    button_task_data.buttons = &buttons;
    button_task_data.mode_button_index = mode_button_index;
    button_task_data.confirm_button_index = confirm_button_index;
    button_task_data.mode_event = TASK_MGR_EVENT_NEXT;
    button_task_data.confirm_event = TASK_MGR_EVENT_CONFIRM;
    const TaskManagerConfig config = {
        {{start_mode_1, &led_data}, {start_mode_2, &led_data}, {start_mode_3, &led_data}},
        {{start_buttons, &button_task_data}}
    };
    if (task_manager_start(&task_manager, &config) != HAL_OK) {
        button_task_data.notification_target = NULL;
        printf("[DEMO] ERROR: Task manager start failed\r\n");
        Error_Handler();
    }
}
