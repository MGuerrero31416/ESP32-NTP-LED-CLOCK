/*
 * User_Settings.c — WiFi configuration values.
 *
 * *** EDIT THESE TO MATCH YOUR NETWORK ***
 *
 * After changing values, rebuild and re-flash:
 *   idf.py build
 *   idf.py -p COMx flash
 */
#include "User_Settings.h"

/* Your WiFi network name and password */
const char USER_WIFI_SSID[] = "UN-Guest";
const char USER_WIFI_PASS[] = "";

/*
 * Set to true to use a static IP address instead of DHCP.
 * When false, the three address fields below are ignored.
 */
const bool USER_WIFI_USE_STATIC_IP = false;
const char USER_WIFI_STATIC_IP_ADDR[]    = "10.120.245.97";
const char USER_WIFI_STATIC_IP_GATEWAY[] = "10.210.245.254";
const char USER_WIFI_STATIC_IP_NETMASK[] = "255.255.255.0";
