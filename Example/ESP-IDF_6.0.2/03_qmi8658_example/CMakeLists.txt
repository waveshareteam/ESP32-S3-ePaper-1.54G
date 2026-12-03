# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(pcf85063_example)

# QMI8658 1.0.1 still declares the umbrella driver component.
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    idf_component_get_property(qmi8658_lib waveshare__qmi8658 COMPONENT_LIB)
    target_link_libraries(${qmi8658_lib} PUBLIC idf::esp_driver_i2c)
endif()
