cmake_minimum_required(VERSION 3.16)

project(TuffWav VERSION 4.2.2 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.c)

if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
  add_subdirectory(vita)
else()
  add_subdirectory(headless)
endif()
