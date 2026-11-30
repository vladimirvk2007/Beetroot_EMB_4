#ifndef LED_TASK_MANAGER_H
#define LED_TASK_MANAGER_H

#include <stdint.h>
#include "stm32f4xx_hal.h"

#define LED_PHASE_DURATION_MS 500U
#define LED_COUNT 3U

typedef enum {
    LED_MODE_SEQUENTIAL_CYCLE = 1,   /* Світиться один світлодіод за раз. */
    LED_MODE_SEQUENTIAL_TOGETHER = 2, /* Світлодіоди вмикаються по черзі та вимикаються разом. */
    LED_MODE_BLINK_TOGETHER = 3       /* Усі світлодіоди блимають разом. */
} LedMode;

typedef struct {
    GPIO_TypeDef* port;
    uint16_t pins[LED_COUNT];
    LedMode mode;
    uint32_t cycle_start_ticks;
    uint8_t phase;
} LedTaskData;

#ifdef __cplusplus
extern "C" {
#endif

/* Усі три світлодіоди мають бути підключені до одного порту; тактування порту вмикає викликач. */
HAL_StatusTypeDef led_task_manager_init(LedTaskData* data, GPIO_TypeDef* port,
                                        uint16_t pin_a, uint16_t pin_b, uint16_t pin_c,
                                        LedMode mode);
HAL_StatusTypeDef led_task_manager_set_mode(LedTaskData* data, LedMode mode);
HAL_StatusTypeDef led_task_manager_process(LedTaskData* data, uint32_t now_ticks);
HAL_StatusTypeDef led_task_manager_all_off(LedTaskData* data);

#ifdef __cplusplus
}
#endif

#endif
