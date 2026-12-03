idf_component_register(
  SRCS "user_app.cpp"
  PRIV_REQUIRES
  esp_driver_gpio
  main
  audio_bsp
  button_bsp
  i2c_bsp
  REQUIRES
  axpPower
  INCLUDE_DIRS ".")
