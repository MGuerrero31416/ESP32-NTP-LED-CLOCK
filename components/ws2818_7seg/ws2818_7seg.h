#ifndef WS2818_7SEG_H
#define WS2818_7SEG_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -----------------------------------------------------------------------
 * Hardware configuration
 * WS2818 4-digit 7-segment clock display connected on a single data wire.
 * Physical layout (left → right) matches the LED chain order:
 *
 *   LED  0     : Left dot      (1 LED)
 *   LED  1– 7  : Digit 0       (d e f a b c g)
 *   LED  8     : Colon bottom  (1 LED)
 *   LED  9–15  : Digit 1       (d e f a b c g)
 *   LED 16     : Colon top     (1 LED)
 *   LED 17–23  : Digit 2       (d e f a b c g)
 *   LED 24     : Right dot     (1 LED)
 *   LED 25–31  : Digit 3       (d e f a b c g)
 *                              = 32 LEDs total
 *
 * Adjust the index defines below if your chain order differs.
 * ----------------------------------------------------------------------- */
#define WS2818_7SEG_GPIO            1    /*!< GPIO number for the data line */
#define WS2818_7SEG_NUM_DIGITS      4    /*!< Number of digits on the display */
#define WS2818_7SEG_LEDS_PER_DIGIT  7    /*!< One WS2818 LED per segment (a–g) */

/* LED index of each display element – edit here to match your hardware */
#define WS2818_7SEG_IDX_DOT_LEFT    0
#define WS2818_7SEG_IDX_DIGIT0      1
#define WS2818_7SEG_IDX_COLON_BOT   8
#define WS2818_7SEG_IDX_DIGIT1      9
#define WS2818_7SEG_IDX_COLON_TOP   16
#define WS2818_7SEG_IDX_DIGIT2      17
#define WS2818_7SEG_IDX_DOT_RIGHT   24
#define WS2818_7SEG_IDX_DIGIT3      25

#define WS2818_7SEG_TOTAL_LEDS      32

/* Segment bit-field layout (applies to each LED within a digit):
 *   bit 0 = segment d  (bottom)
 *   bit 1 = segment e  (bottom-left)
 *   bit 2 = segment f  (top-left)
 *   bit 3 = segment a  (top)
 *   bit 4 = segment b  (top-right)
 *   bit 5 = segment c  (bottom-right)
 *   bit 6 = segment g  (middle)
 */

/* -----------------------------------------------------------------------
 * API
 * ----------------------------------------------------------------------- */

/**
 * @brief Initialise the WS2818 7-segment display driver.
 *
 * Allocates an RMT LED-strip device for the data line defined by
 * WS2818_7SEG_GPIO and clears all segments.
 *
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_init(void);

/**
 * @brief Display an integer (0 – 9999) across all four digits.
 *
 * Leading digits are blank when the value fits in fewer than four digits
 * (e.g. 42 shows "  42").  Pass @p leading_zeros = true to force
 * zero-padding (e.g. "0042").
 *
 * @param value         Integer to display (0 – 9999).
 * @param r             Red brightness (0 – 255).
 * @param g             Green brightness (0 – 255).
 * @param b             Blue brightness (0 – 255).
 * @param leading_zeros Pad with leading zeros when true.
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_show_number(uint16_t value, uint8_t r, uint8_t g, uint8_t b,
                                   bool leading_zeros);

/**
 * @brief Set a single digit position.
 *
 * @param pos   Digit position (0 = leftmost, WS2818_7SEG_NUM_DIGITS-1 = rightmost).
 * @param digit Digit value 0–9; pass 0xFF to blank the digit.
 * @param r     Red brightness (0 – 255).
 * @param g     Green brightness (0 – 255).
 * @param b     Blue brightness (0 – 255).
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_set_digit(uint8_t pos, uint8_t digit,
                                 uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Push all pending pixel changes to the display hardware.
 *
 * Call this after one or more ws2818_7seg_set_digit() calls to make
 * the changes visible.  ws2818_7seg_show_number() calls this internally.
 *
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_refresh(void);

/**
 * @brief Turn off all LED segments.
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_clear(void);

/**
 * @brief Control the centre colon ":" (two dots between digit 1 and digit 2).
 *
 * @param on  true = both dots lit, false = both off.
 * @param r   Red brightness (0 – 255).
 * @param g   Green brightness (0 – 255).
 * @param b   Blue brightness (0 – 255).
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_set_colon(bool on, uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Control the left extra dot.
 *
 * @param on  true = lit, false = off.
 * @param r   Red brightness (0 – 255).
 * @param g   Green brightness (0 – 255).
 * @param b   Blue brightness (0 – 255).
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_set_dot_left(bool on, uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Control the right extra dot.
 *
 * @param on  true = lit, false = off.
 * @param r   Red brightness (0 – 255).
 * @param g   Green brightness (0 – 255).
 * @param b   Blue brightness (0 – 255).
 * @return ESP_OK on success.
 */
esp_err_t ws2818_7seg_set_dot_right(bool on, uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Mapping test – lights each LED individually, one per second.
 *
 * Cycles through all WS2818_7SEG_TOTAL_LEDS LEDs in order (0 … TOTAL-1).
 * For each LED it:
 *   - turns every other LED off
 *   - lights the current LED white at half brightness
 *   - prints the index and a prompt to the ESP_LOG monitor
 *   - waits 1 second
 *
 * After the full sweep it turns all LEDs off.
 * Call this once from app_main (before the main loop) and watch the
 * serial monitor to record which index maps to which physical element.
 * Remove the call when mapping is complete.
 *
 * This function blocks for (WS2818_7SEG_TOTAL_LEDS * 1000) ms.
 */
void ws2818_7seg_run_mapping_test(void);

#ifdef __cplusplus
}
#endif

#endif /* WS2818_7SEG_H */
