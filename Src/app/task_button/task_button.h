#ifndef TASK_BUTTON_H
#define TASK_BUTTON_H

#include "buttons/button.h"
#include "FreeRTOS.h"
#include "task.h"

#define BUTTON_TASK_STACK_WORDS 512U
#define BUTTON_TASK_PERIOD_MS   10U

typedef struct {
    ButtonData* buttons;
    uint8_t mode_button_index;
    uint8_t confirm_button_index;
    TaskHandle_t notification_target;
    uint32_t mode_event;
    uint32_t confirm_event;
} ButtonTaskData;

#ifdef __cplusplus
extern "C" {
#endif

void task_button_run(void* parameter);
HAL_StatusTypeDef task_button_start(ButtonTaskData* data, TaskHandle_t* handle);

#ifdef __cplusplus
}
#endif

#endif
