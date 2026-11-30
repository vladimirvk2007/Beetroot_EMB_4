# RTOS Task Manager Demo - Детальний Опис

## Огляд проекту

Цей демопроект демонструє спосіб організації FreeRTOS-застосунків з використанням FSM (Finite State Machine), управління LED з кількома режимами та обробки кнопок з антидребізком.

Проект складається з трьох основних компонентів:

### 1. Task Manager (FSM - Finite State Machine)
**Файли:** `task_manager.h`, `task_manager.c`

**Призначення:** Управління станами системи та режимами роботи.

**Стани FSM:**
- **INIT** - ініціалізація системи
- **DEINIT** - деініціалізація (підготовка до вимкнення)
- **IDLE** - очікування команд
- **MODE1** - режим 1 (послідовне циклювання LED)
- **MODE2** - режим 2 (послідовне ввімкнення, всі разом вимкнення)
- **MODE3** - режим 3 (синхронне блимання всіх LED)

**Основні функції:**
```c
HAL_StatusTypeDef task_manager_init(TaskManagerData* data);
// Ініціалізація FSM, встановлення стану INIT

HAL_StatusTypeDef task_manager_set_next_mode(TaskManagerData* data);
// Перехід на наступний режим циклічно (1 -> 2 -> 3 -> 1)

HAL_StatusTypeDef task_manager_confirm_mode(TaskManagerData* data);
// Затвердження вибраного режиму та перехід у відповідний стан

HAL_StatusTypeDef task_manager_process(TaskManagerData* data);
// Основна функція обробки - викликається в циклі
```

Функції повертають `HAL_OK` при успіху або `HAL_ERROR` при хибному параметрі чи стані.

---

### 2. LED Task Manager
**Файли:** `led_task_manager.h`, `led_task_manager.c`

**Призначення:** Управління трьома LED з трьома різними режимами роботи.

**LED режими:**

#### Mode 1: SEQUENTIAL_CYCLE
```
Часова шкала:
0.0s ━━━━━━━ LED A ━━━━━━━ (0.5s)
0.5s ━━━━━━━ LED B ━━━━━━━ (0.5s)
1.0s ━━━━━━━ LED C ━━━━━━━ (0.5s)
1.5s ━━━━━━━ LED A ━━━━━━━ (цикл повторюється)

Опис: Один LED включений за раз, послідовно циклюються один за одним
Період циклю: 1.5s
```

#### Mode 2: SEQUENTIAL_TOGETHER
```
Часова шкала:
0.0s ━━━━━━━ LED A ━━━━━━━ (0.5s)
0.5s ━━━━━━━ LED A + B ━━━━━━━ (0.5s)
1.0s ━━━━━━━ LED A + B + C ━━━ (0.5s)
1.5s ═══════ ВСІ ВИМКНЕНІ ════ (0.5s)
2.0s ━━━━━━━ LED A ━━━━━━━ (цикл повторюється)

Опис: LED включаються по черзі, потім разом вимикаються
Період циклю: 2.0s
```

#### Mode 3: BLINK_TOGETHER
```
Часова шкала:
0.0s ═══════ ВСІ ВКЛЮЧЕНІ ════ (0.5s)
0.5s ═══════ ВСІ ВИМКНЕНІ ════ (0.5s)
1.0s ═══════ ВСІ ВКЛЮЧЕНІ ════ (цикл повторюється)

Опис: Усі три LED блимають синхронно
Період циклю: 1.0s (0.5s вкл + 0.5s вимкл)
```

**Основні функції:**
```c
HAL_StatusTypeDef led_task_manager_init(LedTaskData* data, GPIO_TypeDef* port,
                                        uint16_t pin_a, uint16_t pin_b, uint16_t pin_c,
                                        LedMode mode);
// Ініціалізація з вказанням трьох LED і початкового режиму

HAL_StatusTypeDef led_task_manager_set_mode(LedTaskData* data, LedMode mode);
// Зміна режиму в рунтаймі

HAL_StatusTypeDef led_task_manager_process(LedTaskData* data, uint32_t now_ticks);
// Основна функція обробки - викликається регулярно з поточним значенням тактів

HAL_StatusTypeDef led_task_manager_all_off(LedTaskData* data);
// Вимкнення всіх LED
```

---

### 3. Button Manager
**Файли:** `button_manager.h`, `button_manager.c`

**Призначення:** Обробка кнопок із програмним антидребізком.

**Антидребізк (Debouncing):**
- Період антидребізку: 20 мс
- Зміни натискання та відпускання підтверджуються після стабільного сигналу протягом цього часу

**Два каналу кнопок:**
1. **button_mode_next** - переключення режимів (вбудована кнопка KEY, GPIO: PA0)
   - Дія: Циклічно переходить на наступний режим (1 -> 2 -> 3 -> 1)

2. **button_confirm** - затвердження вибору (GPIO: PC15)
   - Дія: Затверджує вибраний режим і переводить систему в відповідний стан

**Основні функції:**
```c
HAL_StatusTypeDef button_manager_init(ButtonManager* bm);
HAL_StatusTypeDef button_manager_add_button(ButtonManager* bm, GPIO_TypeDef* port, uint16_t pin,
                                            const char* name, uint32_t debounce_ms,
                                            uint8_t* button_index);
HAL_StatusTypeDef button_manager_remove_button(ButtonManager* bm, uint8_t button_index);
HAL_StatusTypeDef button_manager_read(ButtonManager* bm, uint8_t button_index,
                                      uint32_t now_ticks, bool* pressed);
```

Функції повертають `HAL_OK` або `HAL_ERROR`. Результат читання записується в `pressed` при успішному виклику.

---

## Архітектура FreeRTOS Задач

### LED Control Task (`led_control_task`)
- **Пріоритет:** `tskIDLE_PRIORITY + 1`
- **Stack:** 512 слів
- **Період:** 50 мс
- **Задача:** Регулярно викликає `led_task_manager_process()` для оновлення стану LED

### Button Control Task (`button_control_task`)
- **Пріоритет:** `tskIDLE_PRIORITY + 1`
- **Stack:** 512 слів
- **Період:** 10 мс
- **Задача:**
  1. Читає стан обох кнопок
  2. При натисканні на кнопку режиму викликає `task_manager_set_next_mode()`
  3. При натисканні на кнопку затвердження викликає `task_manager_confirm_mode()`
  4. Передає новий режим LED-задачі через чергу

### Demo Heartbeat Task (`heartbeat_task`)
- **Пріоритет:** `tskIDLE_PRIORITY + 1`
- **Stack:** 512 слів
- **Період:** 5000 мс (5 с)
- **Задача:** Виводить повідомлення про роботу демо

---

## Потік виконання (Flow)

```
Запуск демо
    ↓
Ініціалізація:
  - Три LED (A, B, C)
  - Task Manager FSM
  - Button Manager
  - LED Task Manager
    ↓
Основний цикл:
  ┌──────────────────────────────────────┐
  │ Button Control Task (період 10ms)    │
  │  - читає кнопки з антидребізком      │
  │  - викликає task_manager_*()         │
  │  - передає режим LED через чергу     │
  │  - викликає task_manager_process()   │
  └──────────────────────────────────────┘
            ↓
  ┌──────────────────────────────────────┐
  │ LED Control Task (період 50ms)       │
  │  - викликає led_task_manager_process()│
  │  - оновлює стан LED                  │
  │  - отримує режим із черги            │
  └──────────────────────────────────────┘
            ↓
  ┌──────────────────────────────────────┐
  │ Heartbeat Task (частота 5000ms)      │
  │  - виводить діагностику              │
  └──────────────────────────────────────┘
```

---

## GPIO Мапінг

| Компонент | GPIO | Функція |
|-----------|------|---------|
| LED A | PA1 | Перший світлодіод |
| LED B | PA2 | Другий світлодіод |
| LED C | PA3 | Третій світлодіод |
| Button Mode (KEY) | PA0 | Переключення режимів |
| Button Confirm | PC15 | Затвердження режиму |

**Примітка:** GPIO відповідають платі STM32F411 (BlackPill). Коректність залежить від реальної конфігурації GPIO на вашій платі.

---

## Як використовувати

### 1. Запуск демо

Демо запускається з `main_cpp()` у `src/app/main_app.cpp`.

### 2. Компіляція

```bash
pio run
```

### 3. Прошивка

```bash
pio run -t upload
```

### 4. Мониторинг через USB CDC

```bash
pio device monitor -b 115200
```

### 5. Керування через кнопки

**Кнопка 1 (Mode, вбудована KEY на PA0):**
- Натисніть → Перейти на наступний режим (1, 2, 3, 1, ...)
- Логи покажуть вибраний режим.

**Кнопка 2 (Confirm, PC15):**
- Натисніть → Затвердити режим і активувати його
- LED почнуть працювати у вибраному режимі
- Логи покажуть підтвердження режиму.

---

## Приклад логів у монітор

```
[HEARTBEAT] demo running
[TASK_MGR] Mode cycled to: 1
[TASK_MGR] Mode confirmed: 1 -> Transitioning to MODE1
[TASK_MGR] State changed to: MODE1
...
```

---

## Розширення

### Добавлення четвертого режиму

Змініть в `led_task_manager.h`:

```c
typedef enum {
    LED_MODE_SEQUENTIAL_CYCLE = 1,
    LED_MODE_SEQUENTIAL_TOGETHER = 2,
    LED_MODE_BLINK_TOGETHER = 3,
    LED_MODE_CUSTOM = 4  // Новий режим
} LedMode;
```

Додайте обробку у функції `led_task_manager_process()` в `led_task_manager.c`:

```c
case LED_MODE_CUSTOM: {
    // Ваша логіка
    break;
}
```

### Додавання третьої кнопки

Додайте кнопку через `button_manager_add_button()` і використовуйте отриманий індекс для читання.

---

## Поради для розроблення

1. **Перевірте GPIO конфігурацію** - переконайтесь, що кнопки та LED підключені до вказаних пінів.

2. **Налаштуйте антидребізк** - якщо кнопки дають помилкові натиски, збільште `debounce_ms` у `button_manager.c`.

3. **Змініть періоди** - редагуйте `phase_duration_ms` у демо для настройки швидкості LED.

4. **Додайте обробку помилок** - для виробничого кода додайте перевірку NULL-покажчиків.

5. **Оптимізація стеку** - спостерігайте за `uxTaskGetStackHighWaterMark()` для оптимізації розмірів стеків задач.

---

## Відомі обмеження

1. **Спільний порт LED** - три світлодіоди LED-менеджера мають бути підключені до одного GPIO-порту.

2. **Фіксовані GPIO** - пін GPIO закодовані. Для гнучкості передайте їх як параметри.

3. **GPIO кнопок** - PA0 і PC15 мають бути доступні як входи; зовнішня кнопка PC15 підключається до землі.

---

**Версія:** 1.0  
**Платформа:** STM32F411 (BlackPill)  
**Framework:** STM32CubeMX + FreeRTOS + PlatformIO  
**Дата:** 2026-11-30
