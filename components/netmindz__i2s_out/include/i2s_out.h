/*
 * I2S Line-Out DAC Driver
 *
 * Standard I2S (Philips) output for external DACs such as ES8311, PCM5102, etc.
 * Outputs 16-bit stereo PCM data over I2S using BCLK, WS (LRCK), and DATA pins.
 */
#pragma once

#include <stdint.h>
#include <sys/types.h>
#include "esp_err.h"

/*
 * Initialize I2S line-out driver
 *   rate: sampling rate, 44100Hz, 48000Hz etc.
 *   bclk_pin: GPIO for bit clock (BCLK/SCK)
 *   ws_pin:   GPIO for word select (WS/LRCK)
 *   data_pin: GPIO for serial data out (DOUT/SD)
 *   returns ESP_OK on success, or error code on failure
 */
esp_err_t i2s_out_init(int rate, int bclk_pin, int ws_pin, int data_pin);

/*
 * Start I2S transmitter
 *   returns ESP_OK on success, or error code on failure
 */
esp_err_t i2s_out_start(void);

/*
 * Stop I2S transmitter but keep driver installed
 *   returns ESP_OK on success, or error code on failure
 */
esp_err_t i2s_out_stop(void);

/*
 * Release I2S driver resources
 *   returns ESP_OK on success, or error code on failure
 */
esp_err_t i2s_out_deinit(void);

/*
 * Send PCM data to I2S transmitter
 *   src: pointer to 16-bit PCM stereo data (interleaved L/R)
 *   size: number of data bytes
 */
void i2s_out_write(const void *src, size_t size);

/*
 * Change sampling rate
 *   rate: sampling rate, 44100Hz, 48000Hz etc.
 *   returns ESP_OK on success, or error code on failure
 */
esp_err_t i2s_out_set_sample_rates(int rate);

