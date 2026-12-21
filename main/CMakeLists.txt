idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    REQUIRES pmodhb3 button temp_button ds18b20_sub driver bts7960 lcd)
