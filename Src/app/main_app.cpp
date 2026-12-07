#include <stdio.h>
#include "main.h"
#include "printf/usb_printf.h"
#include "FreeRTOS.h"
#include "task.h"

static void print_heap_metrics(const char *stage)
{
    // FreeRTOS: отримуємо статистику heap
    size_t free_heap = xPortGetFreeHeapSize();
    size_t min_ever_free = xPortGetMinimumEverFreeHeapSize();

    printf("[%s] Free heap memory: %u bytes | Minimum ever free: %u bytes\n",
           stage, (unsigned)free_heap, (unsigned)min_ever_free);
}

void demo_heap_task(void *pvParameters)
{
    (void)pvParameters;

    printf("\n========== DYNAMIC MEMORY DEMONSTRATION (FreeRTOS) ==========\n\n");

    print_heap_metrics("Start");

    // 1. Виділяємо три блоки пам'яті за допомогою pvPortMalloc()
    printf("\n[1] Allocating three memory blocks:\n");
    void *buf_a = pvPortMalloc(2 * 1024);
    if (buf_a) {
        printf("    - buf_a: 2 KB allocated (address: %p)\n", buf_a);
    } else {
        printf("    - ERROR: Failed to allocate buf_a!\n");
    }

    void *buf_b = pvPortMalloc(4 * 1024);
    if (buf_b) {
        printf("    - buf_b: 4 KB allocated (address: %p)\n", buf_b);
    } else {
        printf("    - ERROR: Failed to allocate buf_b!\n");
    }

    void *buf_c = pvPortMalloc(3 * 1024);
    if (buf_c) {
        printf("    - buf_c: 3 KB allocated (address: %p)\n", buf_c);
    } else {
        printf("    - ERROR: Failed to allocate buf_c!\n");
    }
    print_heap_metrics("After allocation A(2KB), B(4KB), C(3KB)");

    // 2. Демонстрація використання виділеної пам'яті
    printf("\n[2] Writing data to allocated memory:\n");
    if (buf_a) {
        uint8_t *data_a = (uint8_t *)buf_a;
        for (int i = 0; i < 10; i++) {
            data_a[i] = i * 10;
        }
        printf("    - buf_a filled with data (first 10 bytes)\n");
    }

    // 3. Звільняємо середній блок B
    printf("\n[3] Freeing buf_b (4 KB) using vPortFree():\n");
    if (buf_b) {
        vPortFree(buf_b);
        buf_b = NULL;
        printf("    - buf_b freed\n");
    }
    print_heap_metrics("After freeing B(4KB)");

    // 4. Пробуємо виділити новий блок у звільненому місці
    printf("\n[4] Allocating new block (2.5 KB):\n");
    void *buf_d = pvPortMalloc(2560);
    if (buf_d) {
        printf("    - buf_d: 2.5 KB allocated (address: %p)\n", buf_d);
    } else {
        printf("    - ERROR: Failed to allocate 2.5 KB!\n");
    }
    print_heap_metrics("After allocation D(2.5KB)");

    // 5. Демонстрація перевиділення (повинна повернути NULL)
    printf("\n[5] Trying to allocate very large block (100 KB):\n");
    void *buf_huge = pvPortMalloc(100 * 1024);
    if (buf_huge) {
        printf("    - SUCCESS: 100 KB allocated (address: %p)\n", buf_huge);
        vPortFree(buf_huge);
    } else {
        printf("    - EXPECTED: 100 KB allocation failed (insufficient memory)\n");
    }
    print_heap_metrics("After attempting 100KB allocation");

    // 6. Звільняємо всю виділену пам'ять
    printf("\n[6] Freeing all memory:\n");
    if (buf_a) {
        vPortFree(buf_a);
        buf_a = NULL;
        printf("    - buf_a freed\n");
    }

    if (buf_c) {
        vPortFree(buf_c);
        buf_c = NULL;
        printf("    - buf_c freed\n");
    }

    if (buf_d) {
        vPortFree(buf_d);
        buf_d = NULL;
        printf("    - buf_d freed\n");
    }
    print_heap_metrics("After freeing all memory");

    printf("\n========== COMPLETED ==========\n\n");

    // Залишаємо таск живим для подальшої роботи
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

extern "C" void main_cpp()
{

    // Затримка для ініціалізації USB printf
    vTaskDelay(pdMS_TO_TICKS(1000));

    printf("\n[SYSTEM] Initializing demo_heap_task...\n");

    // Запускаємо таск для демонстрації динамічної пам'яті
    if (xTaskCreate(demo_heap_task, "heap_demo", 512, nullptr, tskIDLE_PRIORITY + 2, nullptr) != pdPASS)
    {
        printf("[ERROR] Failed to create demo_heap_task\r\n");
        Error_Handler();
    }

    printf("[SYSTEM] demo_heap_task created successfully\n");
}
