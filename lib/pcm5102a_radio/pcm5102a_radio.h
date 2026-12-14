#ifndef PCM5102A_RADIO_H
#define PCM5102A_RADIO_H

#include "esp_err.h"

/* PCM5102A pins */
#define I2S_BCK_PIN     GPIO_NUM_15
#define I2S_WS_PIN      GPIO_NUM_17
#define I2S_DOUT_PIN    GPIO_NUM_16

/* Reference to MP3 stream (for testing) */
#define RADIO_URL "http://icepe6.infomaniak.ch:80/jazz-wr01-128.mp3"

#ifdef __cplusplus
extern "C" {
#endif

/* Start internet radio (call after Wi-Fi connected) */
void pcm5102a_radio_start(const char *url);

/* Set volume from 0 to 100% */
void pcm5102a_radio_set_volume(int percent);

/* Get current volume */
int pcm5102a_radio_get_volume(void);

/* Stop radio */
void pcm5102a_radio_stop(void);

#ifdef __cplusplus
}
#endif

#endif /* PCM5102A_RADIO_H */
