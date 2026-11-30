# Button Manager - Гнучкий Менеджер Кнопок

## Огляд

`ButtonManager` - це модуль для керування довільною кількістю кнопок з програмним антидребізком.

**Переваги:**
- Динамічна кількість кнопок (до 8 за замовчуванням)
- Антидребізк 20 мс (настроюється)
- Pull-up конфігурація GPIO
- Простий API для читання стану
- Логування кожної кнопки по імені

## API

### 1. Ініціалізація менеджера

```c
ButtonManager btn_mgr;
HAL_StatusTypeDef err = button_manager_init(&btn_mgr);
```

**Параметри:**
- `bm` - вказівник на структуру ButtonManager

**Повертає:**
- `HAL_OK` - успіх
- `HAL_ERROR` - вказівник менеджера дорівнює NULL

**Що робить:**
- Очищує структуру ButtonManager
- Встановлює лічильник кнопок в 0
- Готує до додавання кнопок

---

### 2. Додавання кнопки

```c
uint8_t mode_index;
HAL_StatusTypeDef err = button_manager_add_button(&btn_mgr,
                                     GPIOC,           // GPIO порт
                                     GPIO_PIN_14,     // GPIO пін
                                     "MODE",          // ім'я кнопки
                                     0,               // антидребізк за замовчуванням
                                     &mode_index);    // індекс доданої кнопки
```

**Параметри:**
- `bm` - вказівник на ButtonManager
- `port` - GPIO_TypeDef* (GPIOA, GPIOB, GPIOC...)
- `pin` - uint16_t (GPIO_PIN_0 до GPIO_PIN_15)
- `name` - const char* (ім'я для логування)
- `debounce_ms` - uint32_t (0 = використовувати BTN_DEBOUNCE_MS)
- `button_index` - вказівник на змінну для індексу доданої кнопки; записується лише при успіху

**Повертає:**
- `HAL_OK` - успіх
- `HAL_ERROR` - недійсний вказівник або досягнута максимальна кількість кнопок

**Що робить:**
1. Перевіряє наявність вільного місця
2. Налаштовує GPIO як pull-up вхід
3. Добавляє кнопку в масив
4. Збільшує лічильник кнопок
5. Виводить інформацію в логи

---

### 3. Читання стану кнопки

```c
uint32_t now_ticks = xTaskGetTickCount();
bool pressed;
HAL_StatusTypeDef status = button_manager_read(&btn_mgr, mode_index, now_ticks, &pressed);
```

**Параметри:**
- `bm` - вказівник на ButtonManager
- `button_index` - uint8_t (індекс кнопки, як вона була додана)
- `now_ticks` - uint32_t (поточний тік FreeRTOS)
- `pressed` - вказівник на ознаку нового натискання; записується лише при успіху

**Повертає:**
- `HAL_OK` - читання успішне; `pressed` дорівнює `true` при новому натисканні
- `HAL_ERROR` - недійсний вказівник, індекс поза масивом або кнопка видалена

**Алгоритм антидребізку:**
1. Читає поточний стан GPIO та запам'ятовує час кожної зміни сигналу.
2. Якщо сигнал залишається стабільним протягом часу антидребізку, оновлює підтверджений стан.
3. Записує `true` у `pressed` один раз при підтвердженому натисканні; відпускання також проходить антидребізк.

---

### 4. Видалення кнопки

```c
HAL_StatusTypeDef err = button_manager_remove_button(&btn_mgr, mode_index);
```

Функція видаляє кнопку за індексом та деініціалізує її GPIO-піни, якщо вони не використовуються іншими кнопками менеджера. Індекси інших кнопок не змінюються; звільнений індекс може бути присвоєний новій кнопці.

Менеджер не відстежує використання пінів іншими модулями: не видаляйте кнопку, якщо її пін потрібен іншому модулю.

Повертає `HAL_OK` при успіху або `HAL_ERROR` для недійсного вказівника чи індексу. Не використовуйте індекс видаленої кнопки, навіть якщо він пізніше буде присвоєний іншій кнопці.

---

## Приклад використання

### Спосіб 1: Дві кнопки (як у демо)

```c
ButtonManager btn_mgr;
uint8_t mode_index;
uint8_t confirm_index;

__HAL_RCC_GPIOA_CLK_ENABLE();
__HAL_RCC_GPIOC_CLK_ENABLE();
if (button_manager_init(&btn_mgr) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOA, GPIO_PIN_0, "MODE", 0, &mode_index) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOC, GPIO_PIN_15, "CONFIRM", 0, &confirm_index) != HAL_OK) {
    printf("Button setup failed\r\n");
    return;
}

// У циклі задачі:
for (;;) {
    uint32_t ticks = xTaskGetTickCount();

    bool mode;
    if (button_manager_read(&btn_mgr, mode_index, ticks, &mode) != HAL_OK) {
        printf("MODE button read failed\r\n");
    } else if (mode) {
        printf("MODE button pressed!\r\n");
    }

    bool confirm;
    if (button_manager_read(&btn_mgr, confirm_index, ticks, &confirm) != HAL_OK) {
        printf("CONFIRM button read failed\r\n");
    } else if (confirm) {
        printf("CONFIRM button pressed!\r\n");
    }

    vTaskDelay(pdMS_TO_TICKS(50));
}
```

### Спосіб 2: Три кнопки

```c
ButtonManager btn_mgr;
uint8_t indices[3];

if (button_manager_init(&btn_mgr) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOC, GPIO_PIN_13, "BUTTON1", 15, &indices[0]) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOC, GPIO_PIN_14, "BUTTON2", 20, &indices[1]) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOC, GPIO_PIN_15, "BUTTON3", 25, &indices[2]) != HAL_OK) {
    printf("Button setup failed\r\n");
    return;
}

// Читаємо все три кнопки
for (;;) {
    uint32_t ticks = xTaskGetTickCount();

    for (int i = 0; i < 3; i++) {
        bool pressed;
        if (button_manager_read(&btn_mgr, indices[i], ticks, &pressed) != HAL_OK) {
            printf("Button %d read failed\r\n", i);
        } else if (pressed) {
            printf("Button %d pressed!\r\n", i);
        }
    }

    vTaskDelay(pdMS_TO_TICKS(50));
}
```

### Спосіб 3: З різними антидребізками

```c
ButtonManager btn_mgr;
uint8_t fast_index;
uint8_t normal_index;
uint8_t slow_index;

if (button_manager_init(&btn_mgr) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOC, GPIO_PIN_13, "FAST", 10, &fast_index) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOC, GPIO_PIN_14, "NORMAL", 20, &normal_index) != HAL_OK ||
    button_manager_add_button(&btn_mgr, GPIOC, GPIO_PIN_15, "SLOW", 50, &slow_index) != HAL_OK) {
    printf("Button setup failed\r\n");
    return;
}
```

---

## Константи

```c
#define BTN_DEBOUNCE_MS     20    // Антидребізк за замовчуванням
#define BTN_MAX_BUTTONS      8    // Максимальна кількість кнопок
#define BTN_GPIO_MODE       GPIO_MODE_INPUT       // Режим GPIO
#define BTN_GPIO_PULL       GPIO_PULLUP           // Підтягування до живлення
#define BTN_GPIO_SPEED      GPIO_SPEED_FREQ_LOW   // Низька частота
#define BTN_ACTIVE_LEVEL    GPIO_PIN_RESET        // Активний низький рівень
```

---

## Структури даних

```c
typedef struct {
    GPIO_TypeDef* port;         // GPIO порт (GPIOC, GPIOA...)
    uint16_t pin;               // GPIO пін (GPIO_PIN_13...)
    uint8_t button_index;       // Індекс кнопки в менеджері
    uint32_t debounce_ms;       // Час антидребізку в мілісекундах
    uint32_t last_change_ticks; // Час останньої зміни сигналу (тіки)
    bool raw_pressed;           // Останній прочитаний стан
    bool pressed_state;         // Підтверджений стан
    const char* name;           // Ім'я кнопки для логів
} ButtonState;

typedef struct {
    ButtonState buttons[BTN_MAX_BUTTONS];  // Масив кнопок
    uint8_t button_count;                   // Кількість активних кнопок
} ButtonManager;
```

---

## Логування

Кожна операція виводиться в логи:

```
[BTN_MGR] Manager initialized, max buttons: 8
[BTN_MGR] Button 'MODE' added (index 0, debounce=20ms)
[BTN_MGR] Button 'CONFIRM' added (index 1, debounce=20ms)
```

---

## Поради

1. **Вибір GPIO пінів** - переконайтесь, що піни налаштовані як вхідні в STM32CubeMX (або вони будуть налаштовані у функції `add_button`)

2. **Частота опитування** - у демо кнопки опитуються кожні 10 мс.

3. **Антидребізк** - 20 мс стандартно, але для механічних кнопок з бридом можна збільшити до 30-50 мс

4. **Індекси кнопок** - використовуйте індекси, отримані через `add_button`

5. **Максимальна кількість** - змініть `BTN_MAX_BUTTONS` у button_manager.h якщо потрібно більше 8 кнопок

---

**Версія:** 2.0 (гнучкий API)  
**Платформа:** STM32F411 + FreeRTOS  
**Дата:** 2026-11-30
