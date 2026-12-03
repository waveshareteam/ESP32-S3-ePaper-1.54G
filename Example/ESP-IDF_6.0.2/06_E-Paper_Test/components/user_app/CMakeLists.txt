idf_component_register(
  SRCS "user_app.cpp"
  PRIV_REQUIRES
  driver
  main
  i2c_bsp
  epaper_port
  epaper_lib
  REQUIRES
  axpPower
  INCLUDE_DIRS ".")
