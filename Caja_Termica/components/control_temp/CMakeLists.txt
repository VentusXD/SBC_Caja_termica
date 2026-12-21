idf_component_register(
    SRCS "control_temp.c"
    INCLUDE_DIRS "."
    REQUIRES LCD driver esp_timer freertos
)