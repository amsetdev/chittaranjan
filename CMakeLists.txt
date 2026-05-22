# The following four lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

list(APPEND EXTRA_COMPONENT_DIRS "$ENV{IDF_PATH}/examples/storage/sd_card/sdmmc/components/sd_card")
# list(APPEND EXTRA_COMPONENT_DIRS "$ENV{IDF_PATH}/comp")
message(STATUS "EXTRA_COMPONENT_DIRS.................: $ENV{IDF_PATH}")
set(COMPONENTS main) 

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(mqtt_ssl)

target_add_binary_data(mqtt_ssl.elf "main/mqtt_eclipseprojects_io.pem" TEXT)

target_add_binary_data(mqtt_ssl.elf "main/certificate.pem.crt" TEXT)
target_add_binary_data(mqtt_ssl.elf "main/private.pem.key" TEXT)
target_add_binary_data(mqtt_ssl.elf "main/AmazonRootCA1.pem" TEXT)