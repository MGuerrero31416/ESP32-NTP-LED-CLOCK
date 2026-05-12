#ifndef WIFI_HELPER_H
#define WIFI_HELPER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize WiFi in station mode and connect to the configured network.
 * Blocks until connected or timeout occurs.
 */
void wifi_init_sta(void);

/**
 * Wait for WiFi station to be connected and have an IP address.
 *
 * @param timeout_ms Max wait in milliseconds.
 * @return true if connected before timeout.
 */
bool wifi_wait_for_connection_ms(uint32_t timeout_ms);

/**
 * Return true when the station has obtained an IP address.
 */
bool wifi_is_connected(void);

/**
 * Log current DNS server configuration for WiFi STA netif.
 */
void wifi_log_dns_servers(void);

#ifdef __cplusplus
}
#endif

#endif /* WIFI_HELPER_H */
