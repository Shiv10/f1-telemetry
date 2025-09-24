cmake_minimum_required(VERSION 3.10)
project(telemetry_raceline)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ASIO (header-only, no linking needed usually)
find_package(asio REQUIRED)

# FLTK
find_package(FLTK REQUIRED NO_MODULE)

add_executable(telemetry
    listener.cpp
)

target_link_libraries(telemetry
    PRIVATE
    asio::asio
    fltk
    fltk_images
    fltk_forms
)