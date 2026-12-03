# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(08_Audio_Test)

# esp_codec_dev 1.3.x still declares the umbrella driver component.
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    idf_component_get_property(codec_dev_lib espressif__esp_codec_dev COMPONENT_LIB)
    target_link_libraries(${codec_dev_lib} PRIVATE
        idf::esp_driver_gpio idf::esp_driver_i2c idf::esp_driver_i2s idf::esp_driver_spi)
    # The managed SPI backend uses ESP_IDF_VERSION_VAL without including its header.
    target_compile_options(${codec_dev_lib} PRIVATE -include esp_idf_version.h)
endif()
