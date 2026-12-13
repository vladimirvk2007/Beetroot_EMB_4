# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

FILE(GLOB_RECURSE app_sources ${CMAKE_SOURCE_DIR}/src/*.*)

idf_component_register(SRCS "main.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES espressif__network_provisioning chmorgan__esp-libhelix-mp3 nvs_flash esp_wifi driver esp_http_client esp_ringbuf esp-tls)

