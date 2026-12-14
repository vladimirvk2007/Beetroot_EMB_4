#include "pcm5102a_radio.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "freertos/ringbuf.h"
#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "mp3dec.h"

static const char *TAG = "PCM5102A_RADIO";

#define RINGBUF_SIZE    (256 * 1024) // 256 КБ у PSRAM

static RingbufHandle_t audio_ringbuf = NULL;
static i2s_chan_handle_t tx_handle = NULL;
static uint32_t current_sample_rate = 44100;
static volatile int volume_percent = 10;
static volatile bool radio_running = false;

/* Initialize I2S for PCM5102A */
static void init_i2s(void) {
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 32;
    chan_cfg.dma_frame_num = 512;
    chan_cfg.auto_clear = true;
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

/* Task: load MP3 stream from internet into PSRAM buffer */
static void http_stream_task(void *pvParameters) {
    const char *url = (const char *)pvParameters;
    uint8_t *http_buf = (uint8_t *)heap_caps_malloc(4096, MALLOC_CAP_SPIRAM);

    if (http_buf == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for HTTP buffer");
        vTaskDelete(NULL);
        return;
    }

    while (radio_running) {
        esp_http_client_config_t config = {};
        config.url = url;
        config.timeout_ms = 10000;
        config.buffer_size = 4096;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.user_agent = "ESP32-WebRadio/1.0";

        esp_http_client_handle_t client = esp_http_client_init(&config);
        esp_http_client_set_header(client, "Icy-MetaData", "0");

        int redirects = 0;
        bool connected = false;

        /* HTTP redirect handling loop (301/302/307/308) */
        while (redirects < 5 && radio_running) {
            if (esp_http_client_open(client, 0) != ESP_OK) {
                ESP_LOGE(TAG, "Failed to open connection");
                break;
            }
            esp_http_client_fetch_headers(client);
            int status = esp_http_client_get_status_code(client);

            if (status == 200) {
                connected = true;
                ESP_LOGI(TAG, "Successfully connected (HTTP 200) to stream!");
                break;
            } else if (status == 301 || status == 302 || status == 307 || status == 308) {
                ESP_LOGI(TAG, "Server returned redirect (HTTP %d), following...", status);
                esp_http_client_set_redirection(client);
                esp_http_client_close(client);
                redirects++;
            } else {
                ESP_LOGE(TAG, "Unexpected HTTP status: %d", status);
                break;
            }
        }

        if (connected) {
            while (radio_running) {
                int read_len = esp_http_client_read(client, (char *)http_buf, 4096);
                if (read_len <= 0) {
                    ESP_LOGW(TAG, "Stream interrupted or ended, reconnecting...");
                    break;
                }
                xRingbufferSend(audio_ringbuf, http_buf, read_len, portMAX_DELAY);
            }
        }

        esp_http_client_close(client);
        esp_http_client_cleanup(client);

        if (radio_running) {
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }

    heap_caps_free(http_buf);
    vTaskDelete(NULL);
}

/* Task: decode MP3 and output to PCM5102A */
static void mp3_decode_task(void *pvParameters) {
    HMP3Decoder mp3_dec = MP3InitDecoder();
    MP3FrameInfo frame_info;
    bool need_fade_in = false;

    const int IN_BUF_SIZE = 4096;
    uint8_t *in_buf = (uint8_t *)heap_caps_malloc(IN_BUF_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    int16_t *pcm_buf = (int16_t *)heap_caps_malloc(2304 * sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    int bytes_left = 0;
    bool need_more_data = false;

    if (in_buf == NULL || pcm_buf == NULL) {
        ESP_LOGE(TAG, "Failed to allocate internal SRAM!");
        if (in_buf) heap_caps_free(in_buf);
        if (pcm_buf) heap_caps_free(pcm_buf);
        MP3FreeDecoder(mp3_dec);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Buffering before start...");
    while ((RINGBUF_SIZE - xRingbufferGetCurFreeSize(audio_ringbuf)) < (128 * 1024) && radio_running) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    ESP_LOGI(TAG, "Buffer ready, starting playback!");

    while (radio_running) {
        /* Fetch data from ring buffer if local buffer is low */
        if (bytes_left < 3072 || need_more_data) {
            size_t item_size = 0;
            size_t space = IN_BUF_SIZE - bytes_left;
            if (space == 0) {
                ESP_LOGW(TAG, "Buffer overflow, decoder sleeping");
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }
            uint8_t *data = (uint8_t *)xRingbufferReceiveUpTo(audio_ringbuf, &item_size, pdMS_TO_TICKS(500), space);
            if (data != NULL) {
                memcpy(in_buf + bytes_left, data, item_size);
                bytes_left += item_size;
                vRingbufferReturnItem(audio_ringbuf, data);
                need_more_data = false;
            } else {
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }
        }

        /* Find start of MP3 frame */
        int offset = MP3FindSyncWord(in_buf, bytes_left);
        if (offset < 0) {
            bytes_left = 0;
            continue;
        }
        if (offset > 0) {
            memmove(in_buf, in_buf + offset, bytes_left - offset);
            bytes_left -= offset;
        }

        /* Decode one frame */
        uint8_t *read_ptr = in_buf;
        int err = MP3Decode(mp3_dec, &read_ptr, &bytes_left, pcm_buf, 0);

        if (err == ERR_MP3_NONE) {
            MP3GetLastFrameInfo(mp3_dec, &frame_info);

            if (need_fade_in) {
                int fade_samples = (frame_info.outputSamps < 128) ? frame_info.outputSamps : 128;
                for (int i = 0; i < fade_samples; i++) {
                    pcm_buf[i] = (int16_t)(((int32_t)pcm_buf[i] * i) / fade_samples);
                }
                need_fade_in = false;
            }

            /* Adjust I2S frequency to stream frequency (44100 / 48000 / 32000 Hz) */
            if (frame_info.samprate > 0 && (uint32_t)frame_info.samprate != current_sample_rate) {
                current_sample_rate = frame_info.samprate;
                i2s_channel_disable(tx_handle);
                i2s_std_clk_config_t clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(current_sample_rate);
                i2s_channel_reconfig_std_clock(tx_handle, &clk_cfg);
                i2s_channel_enable(tx_handle);
                ESP_LOGI(TAG, "Audio sample rate: %lu Hz, channels: %d", current_sample_rate, frame_info.nChans);
            }

            /* If stream is mono, duplicate channel to stereo */
            if (frame_info.nChans == 1) {
                for (int i = frame_info.outputSamps - 1; i >= 0; i--) {
                    pcm_buf[i * 2] = pcm_buf[i];
                    pcm_buf[i * 2 + 1] = pcm_buf[i];
                }
                frame_info.outputSamps *= 2;
            }

            /* Shift remaining bytes to buffer start */
            if (bytes_left > 0) {
                memmove(in_buf, read_ptr, bytes_left);
            }

            /* Scale volume (prevents clipping and noise) */
            for (int i = 0; i < frame_info.outputSamps; i++) {
                pcm_buf[i] = (int16_t)(((int32_t)pcm_buf[i] * volume_percent) / 100);
            }

            /* Send PCM to DAC with error check */
            size_t bytes_written = 0;
            esp_err_t write_err = i2s_channel_write(tx_handle, pcm_buf, frame_info.outputSamps * sizeof(int16_t), &bytes_written, pdMS_TO_TICKS(5000));
            if (write_err != ESP_OK) {
                ESP_LOGW(TAG, "Failed to send PCM: %d, wrote %zu bytes", write_err, bytes_written);
            }
        } else {
            if (err == ERR_MP3_INDATA_UNDERFLOW) {
                need_more_data = true;
                need_fade_in = true;
                continue;
            }

            if (err == ERR_MP3_MAINDATA_UNDERFLOW) {
                if (bytes_left > 0) {
                    memmove(in_buf, read_ptr, bytes_left);
                }
                need_fade_in = true;
                continue;
            }

            need_fade_in = true;
            ESP_LOGW(TAG, "MP3 decode error: %d", err);

            if (bytes_left > 0) {
                memmove(in_buf, read_ptr, bytes_left);
            }

            int offset = MP3FindSyncWord(in_buf, bytes_left);
            if (offset < 0) {
                bytes_left = 0;
                continue;
            }
            if (offset > 0) {
                memmove(in_buf, in_buf + offset, bytes_left - offset);
                bytes_left -= offset;
            }
        }
    }

    i2s_channel_disable(tx_handle);
    i2s_del_channel(tx_handle);
    MP3FreeDecoder(mp3_dec);
    heap_caps_free(in_buf);
    heap_caps_free(pcm_buf);

    vTaskDelete(NULL);
}

void pcm5102a_radio_start(const char *url) {
    if (radio_running) {
        ESP_LOGW(TAG, "Radio already running!");
        return;
    }

    if (url == NULL) {
        ESP_LOGE(TAG, "URL cannot be NULL");
        return;
    }

    radio_running = true;

    init_i2s();

    audio_ringbuf = xRingbufferCreateWithCaps(RINGBUF_SIZE, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
    if (audio_ringbuf == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory in PSRAM! Check sdkconfig.");
        radio_running = false;
        return;
    }

    char *url_copy = (char *)heap_caps_malloc(strlen(url) + 1, MALLOC_CAP_DEFAULT);
    if (url_copy == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for URL");
        radio_running = false;
        return;
    }
    strcpy(url_copy, url);

    xTaskCreatePinnedToCore(http_stream_task, "http_stream", 6144, (void *)url_copy, 5, NULL, 0);
    xTaskCreatePinnedToCore(mp3_decode_task, "mp3_decode", 8192, NULL, configMAX_PRIORITIES - 2, NULL, 1);

    ESP_LOGI(TAG, "Radio started: %s", url);
}

void pcm5102a_radio_set_volume(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    volume_percent = percent;
}

int pcm5102a_radio_get_volume(void) {
    return volume_percent;
}

void pcm5102a_radio_stop(void) {
    if (!radio_running) {
        ESP_LOGW(TAG, "Radio not running!");
        return;
    }

    radio_running = false;
    vTaskDelay(pdMS_TO_TICKS(500));

    if (audio_ringbuf != NULL) {
        vRingbufferDelete(audio_ringbuf);
        audio_ringbuf = NULL;
    }

    ESP_LOGI(TAG, "Radio stopped");
}
