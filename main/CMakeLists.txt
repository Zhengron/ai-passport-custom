idf_component_register(
    SRCS "racer_app.c" "racer.c" "racer_render.c"
         "../assets/fonts/racer/racer_font_16.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_timer
)
