#include "task_manager.h"
#include <stdio.h>
#include <string.h>

/* Очікує події кнопок і перемикає підтверджений режим. */
static void task_manager_run(void* parameter) {
    TaskManagerData* data = parameter;
    /* Спочатку вибрано режим 1, але жодна задача режиму не активна. */
    uint8_t selected = 0;
    /* Індекс після останньої задачі означає режим із призупиненими задачами. */
    uint8_t active = TASK_MGR_MODE_COUNT;

    while (1) {
        uint32_t events = 0;
        /* Очікуємо сповіщення та очищуємо отримані біти після читання. */
        if (xTaskNotifyWait(0, UINT32_MAX, &events, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        /* Вибір не перемикає задачі; після режиму без задачі цикл починається знову. */
        if ((events & TASK_MGR_EVENT_NEXT) != 0U) {
            selected = (selected + 1U) % (TASK_MGR_MODE_COUNT + 1U);
            printf("[TASK_MGR] Selected mode: %u\r\n", (unsigned int)(selected + 1U));
        }
        /* Якщо обидві події отримані разом, підтверджуємо вже новий вибір. */
        if ((events & TASK_MGR_EVENT_CONFIRM) != 0U) {
            if (selected != active) {
                /* Попередній режим може не мати активної задачі. */
                if (active < TASK_MGR_MODE_COUNT) {
                    vTaskSuspend(data->tasks[active]);
                    data->mode_states[active] = TASK_MGR_MODE_SUSPENDED;
                }
                active = selected;
                /* Останній режим залишає всі задачі призупиненими, не змінюючи LED. */
                if (active < TASK_MGR_MODE_COUNT) {
                    data->mode_states[active] = TASK_MGR_MODE_ACTIVE;
                    vTaskResume(data->tasks[active]);
                }
            }
            printf("[TASK_MGR] Active mode: %u\r\n", (unsigned int)(active + 1U));
        }
    }
}

/* Створює менеджер, задачі режимів і службові задачі. */
HAL_StatusTypeDef task_manager_start(TaskManagerData* data,
                                     const TaskManagerConfig* config) {
    /* Перевіряємо конфігурацію та переконуємося, що менеджер ще не запущений. */
    if (data == NULL || config == NULL || data->handle != NULL) {
        return HAL_ERROR;
    }
    for (uint8_t i = 0; i < TASK_MGR_MODE_COUNT; i++) {
        if (config->modes[i].start == NULL || data->tasks[i] != NULL) {
            return HAL_ERROR;
        }
    }
    for (uint8_t i = 0; i < TASK_MGR_SERVICE_COUNT; i++) {
        if (config->services[i].start == NULL || data->services[i] != NULL) {
            return HAL_ERROR;
        }
    }

    /* Не запускаємо створені задачі, доки всі дескриптори не будуть готові. */
    vTaskSuspendAll();
    if (xTaskCreate(task_manager_run, "task_manager", TASK_MGR_STACK_WORDS, data,
                    tskIDLE_PRIORITY + 1U, &data->handle) != pdPASS) {
        goto error;
    }

    /* Створюємо задачі режимів і залишаємо їх призупиненими до підтвердження. */
    for (uint8_t i = 0; i < TASK_MGR_MODE_COUNT; i++) {
        TaskHandle_t created = NULL;
        if (config->modes[i].start(config->modes[i].parameter, data->handle,
                                   &created) != HAL_OK ||
            created == NULL || created == data->handle) {
            goto error;
        }
        /* Кожна задача повинна мати власний дескриптор. */
        for (uint8_t j = 0; j < i; j++) {
            if (created == data->tasks[j]) {
                goto error;
            }
        }
        data->tasks[i] = created;
        vTaskSuspend(created);
        data->mode_states[i] = TASK_MGR_MODE_SUSPENDED;
    }
    /* Службові задачі працюватимуть незалежно від вибраного режиму. */
    for (uint8_t i = 0; i < TASK_MGR_SERVICE_COUNT; i++) {
        TaskHandle_t created = NULL;
        if (config->services[i].start(config->services[i].parameter, data->handle,
                                      &created) != HAL_OK ||
            created == NULL || created == data->handle) {
            goto error;
        }
        for (uint8_t j = 0; j < TASK_MGR_MODE_COUNT; j++) {
            if (created == data->tasks[j]) {
                goto error;
            }
        }
        for (uint8_t j = 0; j < i; j++) {
            if (created == data->services[j]) {
                goto error;
            }
        }
        data->services[i] = created;
    }
    /* Усі задачі створені: дозволяємо планувальнику продовжити роботу. */
    (void)xTaskResumeAll();
    return HAL_OK;

error:
    /* Видаляємо збережені задачі та повертаємо дані менеджера до початкового стану. */
    for (uint8_t i = 0; i < TASK_MGR_SERVICE_COUNT; i++) {
        if (data->services[i] != NULL) {
            vTaskDelete(data->services[i]);
        }
    }
    for (uint8_t i = 0; i < TASK_MGR_MODE_COUNT; i++) {
        if (data->tasks[i] != NULL) {
            vTaskDelete(data->tasks[i]);
        }
    }
    if (data->handle != NULL) {
        vTaskDelete(data->handle);
    }
    memset(data, 0, sizeof(*data));
    (void)xTaskResumeAll();
    printf("[TASK_MGR] ERROR: Task creation failed\r\n");
    return HAL_ERROR;
}
