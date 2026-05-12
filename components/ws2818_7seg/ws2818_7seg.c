#include "ws2818_7seg.h"

#include "led_strip.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ws2818_7seg";

/* -----------------------------------------------------------------------
 * 7-segment encoding table
 *
 * Bit mapping matches the physical LED offset within each digit:
 *   bit 0 = segment d  (bottom)
 *   bit 1 = segment e  (bottom-left)
 *   bit 2 = segment f  (top-left)
 *   bit 3 = segment a  (top)
 *   bit 4 = segment b  (top-right)
 *   bit 5 = segment c  (bottom-right)
 *   bit 6 = segment g  (middle)
 *
 *    _
 *   |_|   <- a=top, b=top-right, c=bottom-right, d=bottom,
 *   |_|      e=bottom-left, f=top-left, g=middle
 * ----------------------------------------------------------------------- */
static const uint8_t SEG_DIGITS[10] = {
    0x3F, /* 0: a b c d e f       bit pattern: g=0 c=1 b=1 a=1 f=1 e=1 d=1 */
    0x30, /* 1:   b c             bit pattern: g=0 c=1 b=1 a=0 f=0 e=0 d=0 */
    0x5B, /* 2: a b   d e   g     bit pattern: g=1 c=0 b=1 a=1 f=0 e=1 d=1 */
    0x79, /* 3: a b c d     g     bit pattern: g=1 c=1 b=1 a=1 f=0 e=0 d=1 */
    0x74, /* 4:   b c   f   g     bit pattern: g=1 c=1 b=1 a=0 f=1 e=0 d=0 */
    0x6D, /* 5: a   c d   f g     bit pattern: g=1 c=1 b=0 a=1 f=1 e=0 d=1 */
    0x6F, /* 6: a   c d e f g     bit pattern: g=1 c=1 b=0 a=1 f=1 e=1 d=1 */
    0x38, /* 7: a b c             bit pattern: g=0 c=1 b=1 a=1 f=0 e=0 d=0 */
    0x7F, /* 8: a b c d e f g     bit pattern: all on                       */
    0x7D, /* 9: a b c d   f g     bit pattern: g=1 c=1 b=1 a=1 f=1 e=0 d=1 */
};

static led_strip_handle_t s_strip = NULL;

/* Lookup table: first LED index for each digit position */
static const uint32_t DIGIT_BASE[WS2818_7SEG_NUM_DIGITS] = {
    WS2818_7SEG_IDX_DIGIT0,
    WS2818_7SEG_IDX_DIGIT1,
    WS2818_7SEG_IDX_DIGIT2,
    WS2818_7SEG_IDX_DIGIT3,
};

/* ----------------------------------------------------------------------- */

esp_err_t ws2818_7seg_init(void)
{
    led_strip_config_t strip_cfg = {
        .strip_gpio_num   = WS2818_7SEG_GPIO,
        .max_leds         = WS2818_7SEG_TOTAL_LEDS,
        /* WS2818 uses the same GRB bit-order and timing as WS2812 */
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model        = LED_MODEL_WS2812,
        .flags.invert_out = false,
    };

    led_strip_rmt_config_t rmt_cfg = {
        .clk_src           = RMT_CLK_SRC_DEFAULT,
        .resolution_hz     = 10 * 1000 * 1000, /* 10 MHz */
        .mem_block_symbols = 64,
        .flags.with_dma    = false,
    };

    esp_err_t ret = led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &s_strip);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "led_strip_new_rmt_device failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = led_strip_clear(s_strip);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "led_strip_clear failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Initialised – GPIO%d, %d digits, %d LEDs",
             WS2818_7SEG_GPIO, WS2818_7SEG_NUM_DIGITS, WS2818_7SEG_TOTAL_LEDS);
    return ESP_OK;
}

/* ----------------------------------------------------------------------- */

esp_err_t ws2818_7seg_set_digit(uint8_t pos, uint8_t digit,
                                 uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_strip) {
        return ESP_ERR_INVALID_STATE;
    }
    if (pos >= WS2818_7SEG_NUM_DIGITS) {
        return ESP_ERR_INVALID_ARG;
    }

    /* 0xFF = blank; any value > 9 also blanks */
    uint8_t encoding = (digit <= 9) ? SEG_DIGITS[digit] : 0x00;
    uint32_t base    = DIGIT_BASE[pos];

    for (int seg = 0; seg < WS2818_7SEG_LEDS_PER_DIGIT; seg++) {
        bool on      = (encoding >> seg) & 0x01;
        esp_err_t rc = led_strip_set_pixel(s_strip, base + (uint32_t)seg,
                                           on ? r : 0,
                                           on ? g : 0,
                                           on ? b : 0);
        if (rc != ESP_OK) {
            return rc;
        }
    }
    return ESP_OK;
}

/* ----------------------------------------------------------------------- */

esp_err_t ws2818_7seg_refresh(void)
{
    if (!s_strip) {
        return ESP_ERR_INVALID_STATE;
    }
    return led_strip_refresh(s_strip);
}

/* ----------------------------------------------------------------------- */


/*
| Parameter      | Purpose                                                | Example Value (red-only) |
|----------------|--------------------------------------------------------|--------------------------|
| value          | Number to display (0–9999 for 4 digits)                | 1234                     |
| r              | Red brightness (0–255); main channel for red-only      | 255                      |
| g              | Green brightness (0–255); ignored for red-only         | 0                        |
| b              | Blue brightness (0–255); ignored for red-only          | 0                        |
| leading_zeros  | Show zeros ("0012") or blanks ("  12") for short value | false                    |
*/
esp_err_t ws2818_7seg_show_number(uint16_t value, uint8_t r, uint8_t g, uint8_t b,
                                   bool leading_zeros)
{
    if (!s_strip) {
        return ESP_ERR_INVALID_STATE;
    }
    if (value > 9999) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Decompose into individual digits, most-significant first */
    uint8_t digits[WS2818_7SEG_NUM_DIGITS];
    digits[0] = (uint8_t)(value / 1000);
    digits[1] = (uint8_t)((value / 100) % 10);
    digits[2] = (uint8_t)((value / 10)  % 10);
    digits[3] = (uint8_t)(value % 10);

    /* Determine where leading blanks end */
    int first_nonzero = 0;
    if (!leading_zeros) {
        while (first_nonzero < (WS2818_7SEG_NUM_DIGITS - 1) && digits[first_nonzero] == 0) {
            first_nonzero++;
        }
    }

    for (int i = 0; i < WS2818_7SEG_NUM_DIGITS; i++) {
        uint8_t d    = (i < first_nonzero) ? 0xFF : digits[i]; /* 0xFF = blank */
        esp_err_t rc = ws2818_7seg_set_digit((uint8_t)i, d, r, g, b);
        if (rc != ESP_OK) {
            return rc;
        }
    }

    return led_strip_refresh(s_strip);
}

/* ----------------------------------------------------------------------- */

esp_err_t ws2818_7seg_clear(void)
{
    if (!s_strip) {
        return ESP_ERR_INVALID_STATE;
    }
    return led_strip_clear(s_strip);
}

/* ----------------------------------------------------------------------- */

esp_err_t ws2818_7seg_set_colon(bool on, uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_strip) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t rc;
    rc = led_strip_set_pixel(s_strip, WS2818_7SEG_IDX_COLON_TOP,
                             on ? r : 0, on ? g : 0, on ? b : 0);
    if (rc != ESP_OK) { return rc; }
    rc = led_strip_set_pixel(s_strip, WS2818_7SEG_IDX_COLON_BOT,
                             on ? r : 0, on ? g : 0, on ? b : 0);
    return rc;
}

/* ----------------------------------------------------------------------- */

esp_err_t ws2818_7seg_set_dot_left(bool on, uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_strip) {
        return ESP_ERR_INVALID_STATE;
    }
    return led_strip_set_pixel(s_strip, WS2818_7SEG_IDX_DOT_LEFT,
                               on ? r : 0, on ? g : 0, on ? b : 0);
}

/* ----------------------------------------------------------------------- */

esp_err_t ws2818_7seg_set_dot_right(bool on, uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_strip) {
        return ESP_ERR_INVALID_STATE;
    }
    return led_strip_set_pixel(s_strip, WS2818_7SEG_IDX_DOT_RIGHT,
                               on ? r : 0, on ? g : 0, on ? b : 0);
}

/* ----------------------------------------------------------------------- */

void ws2818_7seg_run_mapping_test(void)
{
    if (!s_strip) {
        ESP_LOGE(TAG, "mapping_test: driver not initialised");
        return;
    }

    ESP_LOGI(TAG, "=== WS2818 LED MAPPING TEST START ===");
    ESP_LOGI(TAG, "Each LED lights up for 1 s. Note which physical element");
    ESP_LOGI(TAG, "lights and record the corresponding LED index printed below.");

    for (int i = 0; i < WS2818_7SEG_TOTAL_LEDS; i++) {
        /* All off first */
        led_strip_clear(s_strip);

        /* Light current LED white at half brightness */
        led_strip_set_pixel(s_strip, (uint32_t)i, 128, 128, 128);
        led_strip_refresh(s_strip);

        ESP_LOGI(TAG, "  LED %2d ON  <-- which element is this?", i);

        vTaskDelay(pdMS_TO_TICKS(3000));
    }

    led_strip_clear(s_strip);
    ESP_LOGI(TAG, "=== WS2818 LED MAPPING TEST DONE ===");
    ESP_LOGI(TAG, "Update WS2818_7SEG_IDX_* defines in ws2818_7seg.h to match.");
}
