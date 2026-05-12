idf_component_register(
    SRCS "ws2818_7seg.c"
    INCLUDE_DIRS "."
    REQUIRES led_strip driver freertos
)
