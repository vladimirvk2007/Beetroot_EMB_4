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
#include "network_provisioning/manager.h"
#include "network_provisioning/scheme_softap.h"
#include "pcm5102a_radio.h"

static const char *TAG = "WIFI_PROV_APP";

#define PROV_POP            "abcd1234"
#define PROV_AP_PREFIX      "PROV_S3_"
#define PROV_AP_PASSWORD    "password123"
#define RESET_BUTTON_GPIO   GPIO_NUM_0
#define RESET_HOLD_MS       3000

static EventGroupHandle_t wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

/* Generate unique Wi-Fi access point name */
static void get_device_service_name(char *service_name, size_t max) {
    uint8_t eth_mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, eth_mac);
    snprintf(service_name, max, "%s%02X%02X%02X",
             PROV_AP_PREFIX, eth_mac[3], eth_mac[4], eth_mac[5]);
}

/* Event handler */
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

/* Task to reset settings via BOOT button (GPIO 0) */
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
    /* 1. Initialize NVS */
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

    pcm5102a_radio_start(RADIO_URL);

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
