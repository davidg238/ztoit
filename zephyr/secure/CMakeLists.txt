cmake_minimum_required(VERSION 3.20.0)
# The secure image under a non-secure ztoit app (#76):
#   west build -b thingy91/nrf9160 -d build-secure ztoit/zephyr/secure
list(APPEND BOARD_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
if(NOT DEFINED ENV{ZEPHYR_BASE})
  message(FATAL_ERROR "ZEPHYR_BASE is not set: source ztoit's env.sh (#42)")
endif()
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(ztoit_secure LANGUAGES C)
target_sources(app PRIVATE src/main.c src/fault.c)
