cmake_minimum_required(VERSION 3.20)
project(synthwave3d LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL3 REQUIRED CONFIG)

add_executable(synthwave 
  src/main.cpp src/scene.cpp src/daylight.cpp src/raster.cpp src/backdrop.cpp
  src/islands.cpp src/wildlife.cpp src/boat.cpp src/tour.cpp src/music.cpp src/screen.cpp)
target_compile_options(synthwave PRIVATE -Wall -Wextra)
target_link_libraries(synthwave PRIVATE SDL3::SDL3)
