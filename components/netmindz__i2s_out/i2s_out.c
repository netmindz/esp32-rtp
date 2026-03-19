y/*
 * I2S Line-Out DAC Driver
 *
 * Standard I2S (Philips) output for external DACs (ES8311, PCM5102, etc.).
 * Uses the legacy ESP-IDF I2S driver (driver/i2s.h) for consistency with
 * the existing spdif_out component.
 *
 * Unlike spdif_out, this driver passes PCM samples directly to the I2S
 * peripheral without any BMC encoding — just plain 16-bit stereo I2S.
 */
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "driver/i2s.h"
#include "esp_log.h"
#include "esp_err.h"

#define TAG "i2s_out"

#define I2S_OUT_NUM         (0)
#define I2S_OUT_SAMPLE_BITS (16)
#define I2S_OUT_CHANNELS    (2)
#define DMA_BUF_COUNT       (4)
#define DMA_BUF_LEN         (256)

typedef struct {
    bool initialized;
    bool started;
    int rate;
    int bclk_pin;
    int ws_pin;
    int data_pin;
} i2s_out_state_t;

static i2s_out_state_t s_i2s = {0};

esp_err_t i2s_out_init(int rate, int bclk_pin, int ws_pin, int data_pin)
{
    if (rate <= 0) {
        ESP_LOGE(TAG, "Invalid sample rate: %d", rate);
        return ESP_ERR_INVALID_ARG;
    }

    if (s_i2s.initialized) {
        ESP_LOGW(TAG, "I2S out already initialized, deinitializing first");
        i2s_driver_uninstall(I2S_OUT_NUM);
        s_i2s.initialized = false;
        s_i2s.started = false;
    }

    i2s_config_t i2s_config = {
        .mode                 = I2S_MODE_MASTER | I2S_MODE_TX,
        .sample_rate          = rate,
        .bits_per_sample      = I2S_OUT_SAMPLE_BITS,
        .channel_format       = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_I2S,
        .intr_alloc_flags     = 0,
        .dma_buf_count        = DMA_BUF_COUNT,
        .dma_buf_len          = DMA_BUF_LEN,
        .use_apll             = true,
        .tx_desc_auto_clear   = true,
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num   = bclk_pin,
        .ws_io_num    = ws_pin,
        .data_out_num = data_pin,
        .data_in_num  = -1,
    };

    esp_err_t err = i2s_driver_install(I2S_OUT_NUM, &i2s_config, 0, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to install I2S driver: %s", esp_err_to_name(err));
        return err;
    }

    err = i2s_set_pin(I2S_OUT_NUM, &pin_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set I2S pins (bclk=%d ws=%d data=%d): %s",
                 bclk_pin, ws_pin, data_pin, esp_err_to_name(err));
        i2s_driver_uninstall(I2S_OUT_NUM);
        return err;
    }

    s_i2s.initialized = true;
    s_i2s.started     = false;
    s_i2s.rate        = rate;
    s_i2s.bclk_pin    = bclk_pin;
    s_i2s.ws_pin      = ws_pin;
    s_i2s.data_pin    = data_pin;

    ESP_LOGI(TAG, "I2S out initialized: rate=%d bclk=%d ws=%d data=%d",
             rate, bclk_pin, ws_pin, data_pin);
    return ESP_OK;
}

esp_err_t i2s_out_start(void)
{
    if (!s_i2s.initialized) {
        ESP_LOGE(TAG, "Cannot start I2S out: not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    if (s_i2s.started) {
        return ESP_OK;
    }

    esp_err_t err = i2s_zero_dma_buffer(I2S_OUT_NUM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to zero I2S DMA buffer: %s", esp_err_to_name(err));
        return err;
    }

    err = i2s_start(I2S_OUT_NUM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start I2S: %s", esp_err_to_name(err));
        return err;
    }

    s_i2s.started = true;
    ESP_LOGI(TAG, "I2S transmitter started");
    return ESP_OK;
}

esp_err_t i2s_out_stop(void)
{
    if (!s_i2s.initialized) {
        ESP_LOGE(TAG, "Cannot stop I2S out: not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    if (!s_i2s.started) {
        return ESP_OK;
    }

    esp_err_t err = i2s_stop(I2S_OUT_NUM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to stop I2S: %s", esp_err_to_name(err));
        return err;
    }

    i2s_zero_dma_buffer(I2S_OUT_NUM);

    s_i2s.started = false;
    ESP_LOGI(TAG, "I2S transmitter stopped");
    return ESP_OK;
}

esp_err_t i2s_out_deinit(void)
{
    if (!s_i2s.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    if (s_i2s.started) {
        esp_err_t err = i2s_out_stop();
        if (err != ESP_OK) {
            return err;
        }
    }

    esp_err_t err = i2s_driver_uninstall(I2S_OUT_NUM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to uninstall I2S driver: %s", esp_err_to_name(err));
        return err;
    }

    s_i2s = (i2s_out_state_t){0};
    ESP_LOGI(TAG, "I2S out deinitialized");
    return ESP_OK;
}

void i2s_out_write(const void *src, size_t size)
{
    if (!s_i2s.started) {
        ESP_LOGW(TAG, "i2s_out_write called while transmitter stopped");
        return;
    }
    if (size == 0) {
        return;
    }

    size_t bytes_written = 0;
    i2s_write(I2S_OUT_NUM, src, size, &bytes_written, portMAX_DELAY);
}

esp_err_t i2s_out_set_sample_rates(int rate)
{
    if (!s_i2s.initialized) {
        ESP_LOGE(TAG, "Cannot change sample rate before initialization");
        return ESP_ERR_INVALID_STATE;
    }

    bool was_started = s_i2s.started;
    int bclk_pin     = s_i2s.bclk_pin;
    int ws_pin       = s_i2s.ws_pin;
    int data_pin     = s_i2s.data_pin;

    /* Tear down and rebuild – simplest way to guarantee APLL is
       recalculated for the new rate. */
    if (was_started) {
        esp_err_t err = i2s_out_stop();
        if (err != ESP_OK) return err;
    }

    esp_err_t err = i2s_driver_uninstall(I2S_OUT_NUM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to uninstall I2S driver: %s", esp_err_to_name(err));
        return err;
    }

    s_i2s.initialized = false;
    s_i2s.started     = false;

    err = i2s_out_init(rate, bclk_pin, ws_pin, data_pin);
    if (err != ESP_OK) return err;

    if (was_started) {
        err = i2s_out_start();
        if (err != ESP_OK) return err;
    }

    ESP_LOGI(TAG, "I2S sample rate changed to %d Hz", rate);
    return ESP_OK;
}

