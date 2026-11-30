#include "task_manager.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

static const char* state_to_string(TaskManagerState state) {
    switch (state) {
        case TASK_MGR_STATE_INIT:
            return "INIT";
        case TASK_MGR_STATE_DEINIT:
            return "DEINIT";
        case TASK_MGR_STATE_IDLE:
            return "IDLE";
        case TASK_MGR_STATE_MODE1:
            return "MODE1";
        case TASK_MGR_STATE_MODE2:
            return "MODE2";
        case TASK_MGR_STATE_MODE3:
            return "MODE3";
        default:
            return "UNKNOWN";
    }
}

HAL_StatusTypeDef task_manager_init(TaskManagerData* data) {
    if (data == NULL) {
        return HAL_ERROR;
    }

    data->current_state = TASK_MGR_STATE_INIT;
    data->next_state = TASK_MGR_STATE_INIT;
    data->mode = 0;
    data->state_enter_ticks = xTaskGetTickCount();

    printf("[TASK_MGR] Initialized, entering %s state\r\n", state_to_string(data->current_state));
    return HAL_OK;
}

HAL_StatusTypeDef task_manager_set_next_mode(TaskManagerData* data) {
    if (data == NULL) {
        return HAL_ERROR;
    }

    data->mode = (data->mode % TASK_MGR_MODE_MAX) + TASK_MGR_MODE_MIN;
    printf("[TASK_MGR] Mode cycled to: %lu\r\n", (unsigned long)data->mode);
    return HAL_OK;
}

HAL_StatusTypeDef task_manager_confirm_mode(TaskManagerData* data) {
    if (data == NULL) {
        return HAL_ERROR;
    }

    TaskManagerState next_state;
    switch (data->mode) {
        case TASK_MGR_MODE_MIN:
            next_state = TASK_MGR_STATE_MODE1;
            break;
        case TASK_MGR_MODE_MIN + 1:
            next_state = TASK_MGR_STATE_MODE2;
            break;
        case TASK_MGR_MODE_MAX:
            next_state = TASK_MGR_STATE_MODE3;
            break;
        default:
            next_state = TASK_MGR_STATE_IDLE;
    }

    /* Підтвердження задає перехід, який виконується під час наступної обробки. */
    data->next_state = next_state;
    printf("[TASK_MGR] Mode confirmed: %lu -> Transitioning to %s\r\n",
           (unsigned long)data->mode, state_to_string(next_state));
    return HAL_OK;
}

HAL_StatusTypeDef task_manager_process(TaskManagerData* data) {
    if (data == NULL) {
        return HAL_ERROR;
    }

    if (data->current_state != data->next_state) {
        data->current_state = data->next_state;
        data->state_enter_ticks = xTaskGetTickCount();
        printf("[TASK_MGR] State changed to: %s\r\n", state_to_string(data->current_state));
    }

    switch (data->current_state) {
        case TASK_MGR_STATE_INIT:
        case TASK_MGR_STATE_DEINIT:
        case TASK_MGR_STATE_IDLE:
        case TASK_MGR_STATE_MODE1:
        case TASK_MGR_STATE_MODE2:
        case TASK_MGR_STATE_MODE3:
            break;
        default:
            return HAL_ERROR;
    }

    return HAL_OK;
}
