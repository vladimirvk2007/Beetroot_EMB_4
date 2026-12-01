#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include <stdint.h>
#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"

#define TASK_MGR_MODE_COUNT      3U
#define TASK_MGR_SERVICE_COUNT   1U
#define TASK_MGR_STACK_WORDS     512U
#define TASK_MGR_EVENT_NEXT      (1UL << 0)
#define TASK_MGR_EVENT_CONFIRM   (1UL << 1)

typedef enum {
    TASK_MGR_MODE_SUSPENDED = 0,
    TASK_MGR_MODE_ACTIVE
} TaskManagerModeState;

typedef struct {
    TaskHandle_t tasks[TASK_MGR_MODE_COUNT];
    TaskManagerModeState mode_states[TASK_MGR_MODE_COUNT];
    TaskHandle_t services[TASK_MGR_SERVICE_COUNT];
    TaskHandle_t handle;
} TaskManagerData;

typedef HAL_StatusTypeDef (*TaskManagerTaskStart)(void* parameter, TaskHandle_t manager,
                                                 TaskHandle_t* handle);

typedef struct {
    TaskManagerTaskStart start;
    void* parameter;
} TaskManagerTask;

typedef struct {
    TaskManagerTask modes[TASK_MGR_MODE_COUNT];
    TaskManagerTask services[TASK_MGR_SERVICE_COUNT];
} TaskManagerConfig;

#ifdef __cplusplus
extern "C" {
#endif

/* Виклик із задачі; data нульова, функції створення не блокуються. */
HAL_StatusTypeDef task_manager_start(TaskManagerData* data,
                                     const TaskManagerConfig* config);

#ifdef __cplusplus
}
#endif

#endif
