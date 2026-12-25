cmake_minimum_required(VERSION 3.16)
# Append: PlatformIO passes its own extra components in the same variable
list(APPEND EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../../../components"
    "${CMAKE_CURRENT_LIST_DIR}/../../../components/drivers"
)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(thingcube)
