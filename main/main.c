/*
 * main.c — WiFi + NTP WS2818 7-segment LED clock
 *
 * This is the entry point for the ESP32-S3 LED clock application.
 * On boot it:
 *   1. Initialises non-volatile storage (NVS) for WiFi credentials cache
 *   2. Connects to WiFi using credentials from User_Settings.c
 *   3. Starts NTP to synchronise the real-time clock over the internet
 *   4. Drives a 4-digit WS2818 addressable-LED 7-segment display
 *      showing HH:MM with a continuously cycling rainbow colour
 */

/* Standard C libraries */
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

/* FreeRTOS (real-time OS that ESP-IDF runs on) */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* ESP-IDF system libraries */
#include "esp_log.h"          /* Serial logging (ESP_LOGI, ESP_LOGE, etc.) */
#include "nvs_flash.h"        /* Non-volatile storage – required by WiFi driver */
#include "esp_event.h"        /* System event loop (WiFi/IP events) */
#include "esp_wifi.h"         /* WiFi driver */
#include "esp_netif.h"        /* Network interface abstraction */
#include "esp_sntp.h"         /* Simple NTP client for time sync */

/* Project modules */
#include "wifi_helper.h"      /* WiFi station connection helper */
#include "User_Settings.h"    /* User-configurable WiFi credentials */
#include "ws2818_7seg.h"      /* WS2818 addressable-LED 7-segment driver */

/*
 * Convert HSV (Hue, Saturation, Value) colour to RGB.
 * Used to smoothly cycle the LED digit colours through the rainbow.
 *
 *   h = hue angle 0–359 (0=red, 120=green, 240=blue)
 *   s = saturation 0–255 (0=white, 255=full colour)
 *   v = brightness  0–255
 *
 * Writes the resulting R, G, B bytes through the output pointers.
 */
static void hsv_to_rgb(uint16_t h, uint8_t s, uint8_t v,
                       uint8_t *r, uint8_t *g, uint8_t *b)
{
    /* Each of the six 60° sectors blends two primary colours */
    uint8_t region = h / 60;
    uint16_t remainder = (h - (uint16_t)(region * 60)) * 256 / 60;

    uint8_t p = (uint8_t)((uint16_t)v * (255 - s) / 255);
    uint8_t q = (uint8_t)((uint16_t)v * (255 - ((uint16_t)s * remainder / 256)) / 255);
    uint8_t t = (uint8_t)((uint16_t)v * (255 - ((uint16_t)s * (255 - remainder) / 256)) / 255);

    switch (region) {
        case 0:  *r = v; *g = t; *b = p; break;
        case 1:  *r = q; *g = v; *b = p; break;
        case 2:  *r = p; *g = v; *b = t; break;
        case 3:  *r = p; *g = q; *b = v; break;
        case 4:  *r = t; *g = p; *b = v; break;
        default: *r = v; *g = p; *b = q; break;
    }
}

/* Tag used for ESP_LOGx() messages from this file – appears in serial monitor */
static const char *TAG = "clock";

/*
 * Timezone in POSIX format.  Change this string to match your location.
 * Examples:  "EST5EDT"  (US Eastern)   "CET-1CEST" (Central Europe)
 *            "CST-8"    (China)        "ICT-7"     (Bangkok)
 * See: https://www.gnu.org/software/libc/manual/html_node/TZ-Variable.html
 */
#define CLOCK_TZ_POSIX  "ICT-7"

/* NTP server used for time synchronisation (pool.ntp.org auto-selects a nearby server) */
#define NTP_SERVER      "pool.ntp.org"

/* Recovery settings for when network/DNS is delayed after boot */
#define WIFI_CONNECT_WAIT_MS          30000
#define NTP_RESTART_INTERVAL_MS       15000

/* Track whether an SNTP sync callback has been received */
static volatile bool s_ntp_synced = false;

static void ntp_sync_cb(struct timeval *tv)
{
    (void)tv;
    s_ntp_synced = true;
    ESP_LOGI(TAG, "NTP sync callback received");
}

/*
 * Initialise the SNTP (Simple Network Time Protocol) client.
 * After WiFi connects, the ESP32 will periodically query the NTP server
 * and update the internal RTC.  The POSIX timezone string makes localtime_r()
 * return the correct local time without manual offset math.
 */
static void ntp_init(void)
{
    setenv("TZ", CLOCK_TZ_POSIX, 1);   /* Set the timezone environment variable */
    tzset();                             /* Apply it to the C library */

    if (esp_sntp_enabled()) {
        esp_sntp_stop();
    }

    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);  /* Poll mode (default interval ~1 h) */
    esp_sntp_setservername(0, NTP_SERVER);
    esp_sntp_set_time_sync_notification_cb(ntp_sync_cb);
    esp_sntp_init();
    ESP_LOGI(TAG, "NTP initialised (server: %s, TZ: %s)", NTP_SERVER, CLOCK_TZ_POSIX);
}

/*
 * app_main() — called by ESP-IDF after the scheduler starts.
 * This is the equivalent of main() on a regular system.
 */
void app_main(void)
{
    /*
     * NVS (Non-Volatile Storage) is a key-value flash partition used
     * internally by the WiFi driver to store calibration data.
     * If it's corrupted or the format changed, erase and re-init.
     */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    /* Bring up the TCP/IP stack, event loop, WiFi, and NTP (in that order) */
    esp_netif_init();                /* Initialise the lightweight TCP/IP stack */
    esp_event_loop_create_default(); /* Create the system event loop (WiFi/IP events) */
    wifi_init_sta();                 /* Connect to WiFi as a station (see wifi_helper.c) */

    if (!wifi_wait_for_connection_ms(WIFI_CONNECT_WAIT_MS)) {
        ESP_LOGW(TAG, "WiFi not connected after %d ms; will still continue and retry NTP", WIFI_CONNECT_WAIT_MS);
    } else {
        ESP_LOGI(TAG, "WiFi connection confirmed before NTP start");
    }
    wifi_log_dns_servers();
    ntp_init();                      /* Start NTP time-sync (see above) */

    /* Initialise the WS2818 addressable-LED 7-segment display on GPIO 1 */
    if (ws2818_7seg_init() != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialise WS2818 7-segment display");
    }

    /*
     * ─── Main loop ───────────────────────────────────────────────
     * Runs once per second.  Each iteration:
     *   • Advances the rainbow hue by 3° (full cycle every 2 min)
     *   • Reads the current local time from the NTP-synced RTC
     *   • Writes HH:MM to the four 7-segment LED digits
     *   • Blinks the colon on even seconds
     */
    static uint16_t led_hue = 0;   /* Persistent hue angle 0-359 */
    int ntp_unsynced_ms = 0;
    while (1) {
        /* Advance colour: +3° per tick → full 360° rainbow in 120 s */
        led_hue = (led_hue + 3) % 360;
        uint8_t cr, cg, cb;                           /* Current RGB colour */
        hsv_to_rgb(led_hue, 255, 180, &cr, &cg, &cb); /* Full saturation, ~70% brightness */

        /* Get current local time (automatically adjusted for timezone) */
        time_t now = 0;
        struct tm ti = {0};
        time(&now);                    /* Seconds since epoch (UTC) */
        localtime_r(&now, &ti);        /* Convert to local time struct */
        bool colon_on = (ti.tm_sec % 2) == 0;  /* Blink colon every second */

        /*
         * Before NTP has synced the year will be 1970.  Once it jumps
         * to 2024+ we know we have a valid time and can display it.
         */
        if (ti.tm_year + 1900 >= 2024) {
            if (s_ntp_synced) {
                ESP_LOGI(TAG, "NTP is synced and local time is valid");
                s_ntp_synced = false;
            }
            ntp_unsynced_ms = 0;

            uint8_t hh = (uint8_t)ti.tm_hour;  /* 0-23 */
            uint8_t mm = (uint8_t)ti.tm_min;   /* 0-59 */

            /* Write each digit individually: digit 0 is leftmost */
            ws2818_7seg_set_digit(0, hh / 10, cr, cg, cb);  /* Tens of hours   */
            ws2818_7seg_set_digit(1, hh % 10, cr, cg, cb);  /* Units of hours  */
            ws2818_7seg_set_digit(2, mm / 10, cr, cg, cb);  /* Tens of minutes */
            ws2818_7seg_set_digit(3, mm % 10, cr, cg, cb);  /* Units of minutes*/
            ws2818_7seg_set_colon(colon_on, cr, cg, cb);    /* Centre colon    */
            ws2818_7seg_set_dot_left(false, 0, 0, 0);       /* Left dot off    */
            ws2818_7seg_set_dot_right(false, 0, 0, 0);      /* Right dot off   */
            ws2818_7seg_refresh();                           /* Push to LEDs    */
        } else {
            /*
             * NTP hasn't synced yet — blank all four digits (0xFF = off)
             * but keep the colon blinking so the user knows it's alive.
             */
            ws2818_7seg_set_digit(0, 0xFF, 0, 0, 0);
            ws2818_7seg_set_digit(1, 0xFF, 0, 0, 0);
            ws2818_7seg_set_digit(2, 0xFF, 0, 0, 0);
            ws2818_7seg_set_digit(3, 0xFF, 0, 0, 0);
            ws2818_7seg_set_colon(colon_on, cr, cg, cb);
            ws2818_7seg_set_dot_left(false, 0, 0, 0);
            ws2818_7seg_set_dot_right(false, 0, 0, 0);
            ws2818_7seg_refresh();

            ntp_unsynced_ms += 1000;
            ESP_LOGW(TAG,
                     "NTP not synced yet (year=%d, sync_status=%d, wifi=%s)",
                     ti.tm_year + 1900,
                     (int)esp_sntp_get_sync_status(),
                     wifi_is_connected() ? "up" : "down");

            if (ntp_unsynced_ms >= NTP_RESTART_INTERVAL_MS) {
                ntp_unsynced_ms = 0;
                if (wifi_is_connected()) {
                    ESP_LOGW(TAG, "Forcing SNTP restart after prolonged unsynced state");
                    wifi_log_dns_servers();
                    ntp_init();
                }
            }
        }

        /* Sleep 1 second before the next update */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
