#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include <stdint.h>
#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"

/* Кількість задач режимів і службових задач; останній режим не має задачі. */
#define TASK_MGR_MODE_COUNT      3U
#define TASK_MGR_SERVICE_COUNT   1U
#define TASK_MGR_STACK_WORDS     512U

/* Біти сповіщень: вибрати наступний режим і підтвердити вибраний. */
#define TASK_MGR_EVENT_NEXT      (1UL << 0)
#define TASK_MGR_EVENT_CONFIRM   (1UL << 1)

/* Стан, заданий менеджером, а не поточний стан задачі в планувальнику. */
typedef enum {
    TASK_MGR_MODE_SUSPENDED = 0,
    TASK_MGR_MODE_ACTIVE
} TaskManagerModeState;

typedef struct {
    /* Дескриптори всіх задач і стани, задані менеджером задачам режимів. */
    TaskHandle_t tasks[TASK_MGR_MODE_COUNT];
    TaskManagerModeState mode_states[TASK_MGR_MODE_COUNT];
    TaskHandle_t services[TASK_MGR_SERVICE_COUNT];
    TaskHandle_t handle;
} TaskManagerData;

/*
 * Створює задачу з параметром parameter. manager можна передати для сповіщень.
 * При HAL_OK записує новий дескриптор у handle; функція не повинна блокуватися.
 */
typedef HAL_StatusTypeDef (*TaskManagerTaskStart)(void* parameter, TaskHandle_t manager,
                                                 TaskHandle_t* handle);

/* Функція створення задачі та аргумент, який вона передає задачі. */
typedef struct {
    TaskManagerTaskStart start;
    void* parameter;
} TaskManagerTask;

/* Задачі режимів розташовані в порядку їх циклічного вибору. */
typedef struct {
    TaskManagerTask modes[TASK_MGR_MODE_COUNT];
    TaskManagerTask services[TASK_MGR_SERVICE_COUNT];
} TaskManagerConfig;

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Викликається із задачі. data має бути нульово ініціалізована та існувати
 * протягом роботи менеджера; аргументи створених задач також мають залишатися
 * доступними. При помилці вже збережені менеджером задачі видаляються.
 */
HAL_StatusTypeDef task_manager_start(TaskManagerData* data,
                                     const TaskManagerConfig* config);

#ifdef __cplusplus
}
#endif

#endif
