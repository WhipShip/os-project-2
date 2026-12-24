#pragma once

// Laptop test only. The small part of the legacy TWAI API that capture.cpp
// uses, with names and values copied from the installed driver/twai.h.
// checks/collect.cpp implements the functions.
// There is no twai_transmit here, so a transmit call would not compile.
#include <cstdint>

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NO_MEM 0x101
#define ESP_ERR_INVALID_STATE 0x103
#define ESP_ERR_TIMEOUT 0x107

typedef uint32_t TickType_t;
#define pdMS_TO_TICKS(ms) (static_cast<TickType_t>(ms))     // 1000 Hz tick

enum gpio_num_t { GPIO_NUM_4 = 4, GPIO_NUM_5 = 5 };
enum twai_mode_t { TWAI_MODE_NORMAL, TWAI_MODE_NO_ACK, TWAI_MODE_LISTEN_ONLY };

struct twai_general_config_t {
    twai_mode_t mode;
    gpio_num_t tx_io;
    gpio_num_t rx_io;
    uint32_t tx_queue_len;
    uint32_t rx_queue_len;
};
// The real default is also 5 for both queues, so forgetting to set them shows.
#define TWAI_GENERAL_CONFIG_DEFAULT(tx, rx, op_mode) {op_mode, tx, rx, 5, 5}

struct twai_timing_config_t {
    uint32_t quanta_resolution_hz;
    uint8_t tseg_1;
    uint8_t tseg_2;
};
#define TWAI_TIMING_CONFIG_500KBITS() {8000000, 11, 4}

struct twai_filter_config_t {
    uint32_t acceptance_code;
    uint32_t acceptance_mask;
    bool single_filter;
};
#define TWAI_FILTER_CONFIG_ACCEPT_ALL() {0, 0xFFFFFFFF, true}

struct twai_message_t {
    uint32_t extd : 1;
    uint32_t rtr : 1;
    uint32_t identifier;
    uint8_t data_length_code;
    uint8_t data[8];
};

esp_err_t twai_driver_install(const twai_general_config_t *general,
                              const twai_timing_config_t *timing,
                              const twai_filter_config_t *filter);
esp_err_t twai_driver_uninstall();
esp_err_t twai_start();
esp_err_t twai_stop();
esp_err_t twai_receive(twai_message_t *msg, TickType_t ticks);
