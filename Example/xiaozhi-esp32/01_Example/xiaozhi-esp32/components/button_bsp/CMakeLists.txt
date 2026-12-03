idf_component_register(
  SRCS "button_bsp.c"
  REQUIRES espressif__button
  PRIV_REQUIRES driver
  INCLUDE_DIRS "./")
