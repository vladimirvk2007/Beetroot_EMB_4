#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include <stdint.h>
#include "stm32f4xx_hal.h"

#define TASK_MGR_MODE_MIN            1
#define TASK_MGR_MODE_MAX            3
#define TASK_MGR_MODE_COUNT          3

typedef enum {
    TASK_MGR_STATE_INIT = 0,
    TASK_MGR_STATE_DEINIT,
    TASK_MGR_STATE_IDLE,
    TASK_MGR_STATE_MODE1,
    TASK_MGR_STATE_MODE2,
    TASK_MGR_STATE_MODE3
} TaskManagerState;

typedef struct {
    TaskManagerState current_state;
    TaskManagerState next_state;
    uint32_t mode;
    uint32_t state_enter_ticks;
} TaskManagerData;

#ifdef __cplusplus
extern "C" {
#endif

HAL_StatusTypeDef task_manager_init(TaskManagerData* data);
/* Вибір режиму не змінює поточний стан до підтвердження та обробки переходу. */
HAL_StatusTypeDef task_manager_set_next_mode(TaskManagerData* data);
HAL_StatusTypeDef task_manager_confirm_mode(TaskManagerData* data);
HAL_StatusTypeDef task_manager_process(TaskManagerData* data);

#ifdef __cplusplus
}
#endif

#endif // TASK_MANAGER_H
