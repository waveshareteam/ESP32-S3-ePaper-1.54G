idf_component_register(
  SRCS "led_bsp.c"
  PRIV_REQUIRES driver esp_timer
  INCLUDE_DIRS "./")
