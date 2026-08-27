#include <stdio.h>
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/idf_additions.h"

#define SHT41_ADDR   0x44
#define I2C_SDA_PIN 11
#define I2C_SCL_PIN 10

static i2c_master_dev_handle_t sht41_dev;

void sht41_init(void) {
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA_PIN,
        .scl_io_num = I2C_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = SHT41_ADDR,
        .scl_speed_hz = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg,&sht41_dev));
}

static uint8_t crc8(const uint8_t *data, size_t len) {
    uint8_t crc = 0xFF;
    for(size_t i = 0; i < len; i++) {
        crc ^= data [i];
        for (int b = 0; b< 8; b++) {
            crc = (crc & 0x80) ? (crc << 1) ^0x31 : (crc << 1);
        }
    }
    return crc;
}

esp_err_t sht41_read(float *temperature, float *humidity) {
    uint8_t cmd = 0xFD; // high repeatability
    ESP_ERROR_CHECK(i2c_master_transmit(sht41_dev, &cmd, 1, -1));
    vTaskDelay(pdMS_TO_TICKS(10));

    uint8_t data[6];
    esp_err_t err = i2c_master_receive(sht41_dev, data, 6, -1);
    if (err != ESP_OK) return err;

    if (crc8(data, 2) != data[2] || crc8(data + 3, 2) != data[5]) {
        ESP_LOGE("SHT41", "CRC mismatch");
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t raw_t = (data[0] << 8) | data[1];
    uint16_t raw_h = (data[3] << 8) | data[4];

    *temperature = -45.0f + 175.0f * (raw_t / 65535.0f);
    *humidity = -6.0f + 125.0f * (raw_h / 65535.0f);
    if (*humidity > 100.0f) *humidity = 100.0f;
    if (*humidity < 0.0f) *humidity = 0.0f;

    return ESP_OK;
}

void app_main(void) {
    sht41_init();
    float t, h;
    while (1) {
        if (sht41_read(&t, &h) == ESP_OK) {
            ESP_LOGI("SHT41", "Temp: %.2f C, RH: %.2f %%", t, h);
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}