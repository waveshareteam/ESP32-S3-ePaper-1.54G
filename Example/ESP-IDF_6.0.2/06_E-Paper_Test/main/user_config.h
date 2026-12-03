#ifndef USER_CONFIG_H
#define USER_CONFIG_H

#define EPD_SPI_NUM        SPI2_HOST
#define ESP32_I2C_DEV_NUM  I2C_NUM_0

#define BOOT_BUTTON_PIN GPIO_NUM_0
#define KEY_BUTTON_PIN  GPIO_NUM_1

/*Low-power wake-up*/
#define ext_wakeup_pin_1 GPIO_NUM_0

/*ESP32 I2C Init*/
#define ESP32_I2C_SDA_PIN GPIO_NUM_18
#define ESP32_I2C_SCL_PIN GPIO_NUM_17

/*i2c dev*/
#define I2C_RTC_DEV_Address        0x51
#define I2C_SHTC3_DEV_Address      0x70           

#endif // !USER_CONFIG_H