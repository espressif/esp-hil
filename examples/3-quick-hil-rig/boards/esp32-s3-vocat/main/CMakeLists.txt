# The board main is self-contained: it talks to the ST77916 QSPI panel through
# the ESP LCD driver stack and renders with the raylib component from the ESP
# Component Registry (declared in idf_component.yml). No BSP involved.
idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_spi esp_driver_gpio esp_lcd
)