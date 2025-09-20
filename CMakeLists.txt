cmake_minimum_required(VERSION 4.1.0)
project(telemetry)

# Find the ASIO package
find_package(asio REQUIRED)

# Add your executable
add_executable(telemetry listener.cpp)

# Link ASIO to your target
target_link_libraries(telemetry PRIVATE asio::asio)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)