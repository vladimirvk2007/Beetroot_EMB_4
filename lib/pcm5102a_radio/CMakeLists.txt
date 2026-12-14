idf_component_register(SRCS "pcm5102a_radio.cpp"
                       INCLUDE_DIRS "."
                       REQUIRES esp_http_client esp_ringbuf chmorgan__esp-libhelix-mp3 esp-tls freertos driver)
