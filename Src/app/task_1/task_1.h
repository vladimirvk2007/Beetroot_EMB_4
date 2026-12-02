#ifndef TASK_1_H
#define TASK_1_H

#include "led/led.h"
#include "FreeRTOS.h"
#include "task.h"

#ifdef __cplusplus
extern "C" {
#endif

void task_1_run(void* parameter);
HAL_StatusTypeDef task_1_start(LedTaskData* leds, TaskHandle_t* handle);

#ifdef __cplusplus
}
#endif

#endif
