#!/bin/bash

# Clean up previous build
rm -rf ./build

# Create build directory
mkdir -p build

# Navigate to build directory and run cmake
cd build || exit 1

# Set vcpkg root and run cmake
export VCPKG_ROOT=$HOME/vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake

# Build the project
cmake --build .
