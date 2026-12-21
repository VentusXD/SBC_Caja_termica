idf_component_register(SRCS "ds18b20_sub.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES  onewire_bus driver ds18b20_sub ds18b20)
