idf_component_register(SRCS "main.c" "wifi_helper.c" "User_Settings.c"
                       REQUIRES ws2818_7seg
                       PRIV_REQUIRES nvs_flash esp_event esp_wifi esp_netif driver esp_timer lwip
                       INCLUDE_DIRS "")
