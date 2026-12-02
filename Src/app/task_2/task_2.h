#ifndef TASK_2_H
#define TASK_2_H

#include "led/led.h"
#include "FreeRTOS.h"
#include "task.h"

#ifdef __cplusplus
extern "C" {
#endif

void task_2_run(void* parameter);
HAL_StatusTypeDef task_2_start(LedTaskData* leds, TaskHandle_t* handle);

#ifdef __cplusplus
}
#endif

#endif
