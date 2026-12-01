#ifndef LED_H
#define LED_H

#include <stdint.h>
#include "stm32f4xx_hal.h"

#define LED_PHASE_DURATION_MS 500U
#define LED_TASK_STACK_WORDS 512U
#define LED_COUNT 3U
#define LED_INDEX_A 0U
#define LED_INDEX_B 1U
#define LED_INDEX_C 2U

typedef struct {
    GPIO_TypeDef* port;
    uint16_t pin;
} LedPin;

typedef struct {
    LedPin leds[LED_COUNT];
} LedTaskData;

#ifdef __cplusplus
extern "C" {
#endif

/* Викликач задає порти й піни та вмикає тактування кожного порту. */
HAL_StatusTypeDef led_init(LedTaskData* data);
HAL_StatusTypeDef led_write(const LedTaskData* data, uint8_t index, GPIO_PinState state);
HAL_StatusTypeDef led_write_all(const LedTaskData* data, GPIO_PinState state);

#ifdef __cplusplus
}
#endif

#endif
