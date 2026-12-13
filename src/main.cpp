#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "driver/gpio.h"

#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "freertos/ringbuf.h"
#include "driver/i2s_std.h"
#include "mp3dec.h"

#include "network_provisioning/manager.h"
#include "network_provisioning/scheme_softap.h"

static const char *TAG = "WIFI_PROV_APP";

/* Налаштування точки доступу для провіжинінгу */
#define PROV_POP            "abcd1234"       // PIN-код (Proof of Possession)
#define PROV_AP_PREFIX      "PROV_S3_"       // Назва Wi-Fi мережі пристрою
#define PROV_AP_PASSWORD    "password123"    // Пароль до точки доступу ESP32 (мін. 8 символів або NULL для відкритої)
#define RESET_BUTTON_GPIO   GPIO_NUM_0       // Кнопка BOOT
#define RESET_HOLD_MS       3000             // Утримання 3 сек для скидання

/* Піни PCM5102A (SCK -> GND, XSMT -> 3.3V, VIN -> 3.3V) */
#define I2S_BCK_PIN     GPIO_NUM_15
#define I2S_WS_PIN      GPIO_NUM_17
#define I2S_DOUT_PIN    GPIO_NUM_16

/* Посилання на MP3-потік (для тесту) */
#define RADIO_URL "http://icepe6.infomaniak.ch:80/jazz-wr01-128.mp3"
#define RINGBUF_SIZE    (256 * 1024) // 256 КБ у PSRAM

static RingbufHandle_t audio_ringbuf = NULL;
static i2s_chan_handle_t tx_handle = NULL;
static uint32_t current_sample_rate = 44100;

/* Гучність від 0 до 100% (почніть з 20-30%, щоб прибрати рипіння) */
static volatile int volume_percent = 15;

static EventGroupHandle_t wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

/* Ініціалізація I2S для PCM5102A */
static void init_i2s(void) {
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 16;
    chan_cfg.dma_frame_num = 1024;
    chan_cfg.auto_clear = true; // Автоматично очищає DMA-буфер при затримці даних
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle, NULL));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(current_sample_rate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCK_PIN,
            .ws = I2S_WS_PIN,
            .dout = I2S_DOUT_PIN,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = { false, false, false },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(tx_handle));
}

/* Задача 1 (Core 0): завантаження MP3-потоку з інтернету в PSRAM буфер */
static void http_stream_task(void *pvParameters) {
    uint8_t *http_buf = (uint8_t *)heap_caps_malloc(4096, MALLOC_CAP_SPIRAM);

    while (1) {
        esp_http_client_config_t config = {};
        config.url = RADIO_URL;
        config.timeout_ms = 10000;
        config.buffer_size = 4096;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.user_agent = "ESP32-WebRadio/1.0"; // Деякі сервери блокують запити без User-Agent

        esp_http_client_handle_t client = esp_http_client_init(&config);
        esp_http_client_set_header(client, "Icy-MetaData", "0");

        int redirects = 0;
        bool connected = false;

        /* Цикл обробки HTTP-редіректів (301/302/307/308) */
        while (redirects < 5) {
            if (esp_http_client_open(client, 0) != ESP_OK) {
                ESP_LOGE("RADIO", "Помилка відкриття з'єднання");
                break;
            }
            esp_http_client_fetch_headers(client);
            int status = esp_http_client_get_status_code(client);

            if (status == 200) {
                connected = true;
                ESP_LOGI("RADIO", "Успішне підключення (HTTP 200) до потоку!");
                break;
            } else if (status == 301 || status == 302 || status == 307 || status == 308) {
                ESP_LOGI("RADIO", "Сервер повернув редірект (HTTP %d), переходимо...", status);
                esp_http_client_set_redirection(client);
                esp_http_client_close(client);
                redirects++;
            } else {
                ESP_LOGE("RADIO", "Неочікуваний HTTP статус: %d", status);
                break;
            }
        }

        if (connected) {
            while (1) {
                int read_len = esp_http_client_read(client, (char *)http_buf, 4096);
                if (read_len <= 0) {
                    ESP_LOGW("RADIO", "Потік перервався або закінчився, перепідключення...");
                    break;
                }
                xRingbufferSend(audio_ringbuf, http_buf, read_len, portMAX_DELAY);
            }
        }

        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

/* Задача 2 (Core 1): декодування MP3 і вивід на PCM5102A */
static void mp3_decode_task(void *pvParameters) {
    HMP3Decoder mp3_dec = MP3InitDecoder();
    MP3FrameInfo frame_info;

    const int IN_BUF_SIZE = 4096;
    uint8_t *in_buf = (uint8_t *)heap_caps_malloc(IN_BUF_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    int16_t *pcm_buf = (int16_t *)heap_caps_malloc(2304 * sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    int bytes_left = 0;

    if (in_buf == NULL || pcm_buf == NULL) {
        ESP_LOGE("RADIO", "Помилка виділення внутрішньої SRAM!");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI("RADIO", "Накопичення буфера перед стартом...");
    while ((RINGBUF_SIZE - xRingbufferGetCurFreeSize(audio_ringbuf)) < (64 * 1024)) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    ESP_LOGI("RADIO", "Буфер готовий, старт відтворення!");

    while (1) {
        /* Добираємо дані з кільцевого буфера, якщо в локальному залишилось мало */
        if (bytes_left < 2048) {
            size_t item_size = 0;
            size_t space = IN_BUF_SIZE - bytes_left;
            uint8_t *data = (uint8_t *)xRingbufferReceiveUpTo(audio_ringbuf, &item_size, pdMS_TO_TICKS(1000), space);
            if (data != NULL) {
                memcpy(in_buf + bytes_left, data, item_size);
                bytes_left += item_size;
                vRingbufferReturnItem(audio_ringbuf, data);
            } else {
                continue;
            }
        }

        /* Шукаємо початок MP3-фрейму */
        int offset = MP3FindSyncWord(in_buf, bytes_left);
        if (offset < 0) {
            bytes_left = 0;
            continue;
        }
        if (offset > 0) {
            memmove(in_buf, in_buf + offset, bytes_left - offset);
            bytes_left -= offset;
        }

        /* Декодуємо один фрейм */
        uint8_t *read_ptr = in_buf;
        int err = MP3Decode(mp3_dec, &read_ptr, &bytes_left, pcm_buf, 0);

        if (err == ERR_MP3_NONE) {
            MP3GetLastFrameInfo(mp3_dec, &frame_info);

            /* Підлаштовуємо частоту I2S під частоту потоку (44100 / 48000 / 32000 Гц) */
            if (frame_info.samprate > 0 && (uint32_t)frame_info.samprate != current_sample_rate) {
                current_sample_rate = frame_info.samprate;
                i2s_channel_disable(tx_handle);
                i2s_std_clk_config_t clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(current_sample_rate);
                i2s_channel_reconfig_std_clock(tx_handle, &clk_cfg);
                i2s_channel_enable(tx_handle);
                ESP_LOGI("RADIO", "Частота звуку: %lu Гц, канали: %d", current_sample_rate, frame_info.nChans);
            }

            /* Якщо потік моно — дублюємо канал у стерео */
            if (frame_info.nChans == 1) {
                for (int i = frame_info.outputSamps - 1; i >= 0; i--) {
                    pcm_buf[i * 2] = pcm_buf[i];
                    pcm_buf[i * 2 + 1] = pcm_buf[i];
                }
                frame_info.outputSamps *= 2;
            }

            /* Зсуваємо залишок байтів на початок буфера */
            if (bytes_left > 0) {
                memmove(in_buf, read_ptr, bytes_left);
            }

            /* Масштабування гучності (прибирає перевантаження та рипіння) */
            for (int i = 0; i < frame_info.outputSamps; i++) {
                pcm_buf[i] = (int16_t)(((int32_t)pcm_buf[i] * volume_percent) / 100);
            }

            /* Відправляємо PCM у ЦАП PCM5102A */
            size_t bytes_written = 0;
            i2s_channel_write(tx_handle, pcm_buf, frame_info.outputSamps * sizeof(int16_t), &bytes_written, portMAX_DELAY);
        } else {
            /* Пропускаємо пошкоджений байт і шукаємо наступний фрейм */
            if (bytes_left > 0) {
                memmove(in_buf, in_buf + 1, bytes_left - 1);
                bytes_left--;
            }
        }
    }
}

/* Головна функція запуску радіо (викликати після підключення Wi-Fi) */
void start_web_radio(void) {
    init_i2s();
    /* Створюємо кільцевий буфер на 256 КБ у PSRAM */
    audio_ringbuf = xRingbufferCreateWithCaps(RINGBUF_SIZE, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
    if (audio_ringbuf == NULL) {
        ESP_LOGE("RADIO", "Не вдалося виділити пам'ять у PSRAM! Перевірте sdkconfig.");
        return;
    }

    xTaskCreatePinnedToCore(http_stream_task, "http_stream", 6144, NULL, 5, NULL, 0);
    xTaskCreatePinnedToCore(mp3_decode_task, "mp3_decode", 8192, NULL, 6, NULL, 1);
}


/* Генерація унікальної назви Wi-Fi точки доступу */
static void get_device_service_name(char *service_name, size_t max) {
    uint8_t eth_mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, eth_mac);
    snprintf(service_name, max, "%s%02X%02X%02X",
             PROV_AP_PREFIX, eth_mac[3], eth_mac[4], eth_mac[5]);
}

/* Обробник подій */
static void event_handler(void *arg, esp_event_base_t event_base,
                          int32_t event_id, void *event_data) {
    if (event_base == NETWORK_PROV_EVENT) {
        switch (event_id) {
            case NETWORK_PROV_START:
                ESP_LOGI(TAG, "SoftAP provisioning started. Connect to the device's Wi-Fi network.");
                break;
            case NETWORK_PROV_WIFI_CRED_RECV: {
                wifi_sta_config_t *wifi_sta_cfg = (wifi_sta_config_t *)event_data;
                ESP_LOGI(TAG, "Received home Wi-Fi credentials -> SSID: %s", (const char *)wifi_sta_cfg->ssid);
                break;
            }
            case NETWORK_PROV_WIFI_CRED_FAIL: {
                network_prov_wifi_sta_fail_reason_t *reason = (network_prov_wifi_sta_fail_reason_t *)event_data;
                ESP_LOGE(TAG, "Wi-Fi connection failed (%s). Please try again...",
                         (*reason == NETWORK_PROV_WIFI_STA_AUTH_ERROR) ? "Incorrect password" : "Network not found");
                network_prov_mgr_reset_wifi_sm_state_on_failure();
                break;
            }
            case NETWORK_PROV_WIFI_CRED_SUCCESS:
                ESP_LOGI(TAG, "Successfully connected to the router.");
                break;
            case NETWORK_PROV_END:
                network_prov_mgr_deinit();
                ESP_LOGI(TAG, "Provisioning access point stopped.");
                break;
            default:
                break;
        }
    } else if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                esp_wifi_connect();
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGW(TAG, "Wi-Fi connection lost. Reconnecting...");
                esp_wifi_connect();
                break;
            default:
                break;
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP address: " IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

/* Задача скидання налаштувань по кнопці BOOT (GPIO 0) */
static void button_reset_task(void *pvParameters) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << RESET_BUTTON_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);

    int hold_time = 0;
    while (1) {
        if (gpio_get_level(RESET_BUTTON_GPIO) == 0) {
            hold_time += 100;
            if (hold_time >= RESET_HOLD_MS) {
                ESP_LOGW(TAG, "Resetting Wi-Fi provisioning and restarting...");
                network_prov_mgr_reset_wifi_provisioning();
                esp_restart();
            }
        } else {
            hold_time = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

extern "C" void app_main(void) {
    /* 1. Ініціалізація NVS */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* 2. Ініціалізація мережі та подій */
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_event_handler_register(NETWORK_PROV_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL));

    /* 3. Створюємо інтерфейси STA (клієнт) та AP (точка доступу) */
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    /* 4. Ініціалізація менеджера провіжинінгу зі схемою SoftAP */
    network_prov_mgr_config_t config = {}; // Обнуляє всі нові поля структури
    config.scheme = network_prov_scheme_softap;
    config.scheme_event_handler = NETWORK_PROV_EVENT_HANDLER_NONE;

    ESP_ERROR_CHECK(network_prov_mgr_init(config));

    xTaskCreate(button_reset_task, "button_reset_task", 2048, NULL, 5, NULL);

    /* 5. Перевірка збережених налаштувань */
    bool provisioned = false;
    ESP_ERROR_CHECK(network_prov_mgr_is_wifi_provisioned(&provisioned));

    if (!provisioned) {
        ESP_LOGI(TAG, "Starting SoftAP provisioning...");
        char service_name[16];
        get_device_service_name(service_name, sizeof(service_name));

        ESP_ERROR_CHECK(network_prov_mgr_start_provisioning(
            NETWORK_PROV_SECURITY_1,
            (const void *)PROV_POP,
            service_name,
            PROV_AP_PASSWORD
        ));
        ESP_LOGI(TAG, "Provisioning Wi-Fi: %s | Wi-Fi password: %s | Proof of Possession (PoP): %s",
                 service_name, PROV_AP_PASSWORD, PROV_POP);
    } else {
        ESP_LOGI(TAG, "Connecting to the saved Wi-Fi network...");
        network_prov_mgr_deinit();
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_start());
        /* Вимкнути енергозбереження Wi-Fi */
        ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
        esp_wifi_set_max_tx_power(60);
    }

    xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT, false, true, portMAX_DELAY);
    ESP_LOGI(TAG, "Ready.");

    start_web_radio();

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
