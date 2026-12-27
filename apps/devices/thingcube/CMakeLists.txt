cmake_minimum_required(VERSION 3.16)
# Append: PlatformIO passes its own extra components in the same variable.
# Name each component: ESP-IDF builds all it finds, and meo_radioproxy needs a Zigbee radio.
list(APPEND EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../../../components/meo_common"
    "${CMAKE_CURRENT_LIST_DIR}/../../../components/meo_device"
    "${CMAKE_CURRENT_LIST_DIR}/../../../components/drivers"
)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(thingcube)
