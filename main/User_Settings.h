/*
 * User_Settings.h — Declarations for user-configurable WiFi parameters.
 *
 * Edit the corresponding values in User_Settings.c to set your WiFi
 * network name, password, and optional static IP configuration.
 */
#ifndef USER_SETTINGS_H
#define USER_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

/* WiFi network name (SSID) and password */
extern const char USER_WIFI_SSID[];
extern const char USER_WIFI_PASS[];

/* Set to true to use a fixed IP instead of DHCP */
extern const bool USER_WIFI_USE_STATIC_IP;

/* Static IP settings (only used when USER_WIFI_USE_STATIC_IP is true) */
extern const char USER_WIFI_STATIC_IP_ADDR[];
extern const char USER_WIFI_STATIC_IP_GATEWAY[];
extern const char USER_WIFI_STATIC_IP_NETMASK[];

#endif /* USER_SETTINGS_H */
