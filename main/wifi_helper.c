

/*
 * wifi_helper.c — WiFi station (STA) connection helper
 *
 * Connects the ESP32 to a WiFi access point using credentials defined in
 * User_Settings.c.  Supports both DHCP and static-IP modes.
 *
 * The function wifi_init_sta() blocks for up to 10 seconds waiting for
 * an IP address, then returns regardless (the clock can start while WiFi
 * keeps retrying in the background).
 */

#include "wifi_helper.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "User_Settings.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/ip4_addr.h"
#include "lwip/dns.h"

static const char *TAG = "wifi_helper";

/* FreeRTOS event group used to signal when WiFi has obtained an IP */
static EventGroupHandle_t s_wifi_event_group;

/* Guard to log the IP address only once per connection */
static bool s_ip_logged;

/* True only after IP_EVENT_STA_GOT_IP is received */
static bool s_wifi_connected;

/* Bit set in the event group when we receive an IP */
#define WIFI_CONNECTED_BIT BIT0

/*
 * Event handler called by the ESP event loop for WiFi and IP events.
 * - On disconnect: automatically retry the connection.
 * - On got-IP: log the address and signal the event group so
 *   wifi_init_sta() can stop blocking.
 */
static void wifi_event_handler(void *arg,
                               esp_event_base_t event_base,
                               int32_t event_id,
                               void *event_data)
{
    (void)arg;

    /* WiFi lost — try reconnecting immediately */
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        s_ip_logged = false;
        s_wifi_connected = false;
        esp_wifi_connect();
        ESP_LOGW(TAG, "WiFi disconnected, retrying connection");
        return;
    }

    /* DHCP (or static) lease obtained — we now have an IP address */
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        if (event && !s_ip_logged) {
            ESP_LOGI(TAG, "WiFi connected with IP: " IPSTR, IP2STR(&event->ip_info.ip));
            ESP_LOGI(TAG, "WiFi connected to SSID: %s", USER_WIFI_SSID);
            s_ip_logged = true;
        }
        /* Disable WiFi power-save so NTP packets aren't delayed */
        esp_wifi_set_ps(WIFI_PS_NONE);
        s_wifi_connected = true;
        /* Unblock wifi_init_sta() */
        if (s_wifi_event_group) {
            xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        }
    }
}

bool wifi_wait_for_connection_ms(uint32_t timeout_ms)
{
    if (s_wifi_connected) {
        return true;
    }
    if (!s_wifi_event_group) {
        return false;
    }

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT,
                                           pdFALSE,
                                           pdFALSE,
                                           pdMS_TO_TICKS(timeout_ms));
    return ((bits & WIFI_CONNECTED_BIT) != 0);
}

bool wifi_is_connected(void)
{
    return s_wifi_connected;
}

void wifi_log_dns_servers(void)
{
    const ip_addr_t *dns0 = dns_getserver(0);
    const ip_addr_t *dns1 = dns_getserver(1);
    const ip_addr_t *dns2 = dns_getserver(2);

    ESP_LOGI(TAG, "DNS[0]=%s", dns0 ? ipaddr_ntoa(dns0) : "(null)");
    ESP_LOGI(TAG, "DNS[1]=%s", dns1 ? ipaddr_ntoa(dns1) : "(null)");
    ESP_LOGI(TAG, "DNS[2]=%s", dns2 ? ipaddr_ntoa(dns2) : "(null)");
}

/*
 * Initialise WiFi in station (client) mode and connect to the AP.
 *
 * Prerequisites: esp_netif_init() and esp_event_loop_create_default()
 *                must have been called already (done in app_main).
 *
 * Blocks up to 10 s for an IP.  If the timeout expires the clock starts
 * anyway; WiFi keeps retrying in the background via the event handler.
 */
void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();
    s_ip_logged = false;
    s_wifi_connected = false;

    /* Create the default WiFi station network interface */
    esp_netif_create_default_wifi_sta();

    /* Initialise the WiFi driver with default config */
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_storage(WIFI_STORAGE_RAM);  /* Don't persist config to NVS */

    /* Register our event handler for WiFi and IP events */
    esp_event_handler_instance_t wifi_event_instance;
    esp_event_handler_instance_t ip_event_instance;
    esp_event_handler_instance_register(WIFI_EVENT,
                                        ESP_EVENT_ANY_ID,
                                        &wifi_event_handler,
                                        NULL,
                                        &wifi_event_instance);
    esp_event_handler_instance_register(IP_EVENT,
                                        IP_EVENT_STA_GOT_IP,
                                        &wifi_event_handler,
                                        NULL,
                                        &ip_event_instance);

    /*
     * Optional static IP — if enabled in User_Settings.c, disable DHCP
     * and apply the fixed address/gateway/netmask before connecting.
     */
    esp_netif_t *esp_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (USER_WIFI_USE_STATIC_IP && esp_netif) {
        esp_netif_dhcpc_stop(esp_netif);       /* Turn off DHCP client */
        esp_netif_ip_info_t ip_info = {0};
        ip4_addr_t ip4 = {0};
        if (ip4addr_aton(USER_WIFI_STATIC_IP_ADDR, &ip4)) {
            ip_info.ip.addr = ip4.addr;
        }
        if (ip4addr_aton(USER_WIFI_STATIC_IP_GATEWAY, &ip4)) {
            ip_info.gw.addr = ip4.addr;
        }
        if (ip4addr_aton(USER_WIFI_STATIC_IP_NETMASK, &ip4)) {
            ip_info.netmask.addr = ip4.addr;
        }
        esp_netif_set_ip_info(esp_netif, &ip_info);
        ESP_LOGI(TAG, "Using static IP %s", USER_WIFI_STATIC_IP_ADDR);
    }

    /* Copy SSID and password from user settings into the WiFi config struct */
    wifi_config_t wifi_config = { 0 };
    strncpy((char *)wifi_config.sta.ssid, USER_WIFI_SSID, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, USER_WIFI_PASS, sizeof(wifi_config.sta.password) - 1);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_OPEN;  /* Accept any auth (WPA2 negotiated automatically) */

    /* Apply config and start the WiFi driver */
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();
    esp_wifi_set_ps(WIFI_PS_NONE);   /* Disable power-save for reliable NTP */

    ESP_LOGI(TAG, "Connecting to Wi-Fi %s ...", USER_WIFI_SSID);
    esp_wifi_connect();

    /* Block up to 10 s waiting for the WIFI_CONNECTED_BIT from the event handler */
    EventBits_t bits = 0;
    if (s_wifi_event_group) {
        bits = xEventGroupWaitBits(s_wifi_event_group,
                                   WIFI_CONNECTED_BIT,
                                   pdFALSE,   /* Don't clear the bit */
                                   pdFALSE,   /* Wait for any bit (only one) */
                                   pdMS_TO_TICKS(10000));
    }

    if ((bits & WIFI_CONNECTED_BIT) == 0) {
        ESP_LOGW(TAG, "WiFi connection timeout - proceeding anyway");
    }
}
