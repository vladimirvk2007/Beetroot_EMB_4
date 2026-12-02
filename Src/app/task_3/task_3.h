#ifndef TASK_3_H
#define TASK_3_H

#include "led/led.h"
#include "FreeRTOS.h"
#include "task.h"

#ifdef __cplusplus
extern "C" {
#endif

void task_3_run(void* parameter);
HAL_StatusTypeDef task_3_start(LedTaskData* leds, TaskHandle_t* handle);

#ifdef __cplusplus
}
#endif

#endif
