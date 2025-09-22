ifconfig | grep "inet " | grep -Fv 127.0.0.1 | awk '{print $2}'

# Create a 'build' directory (best practice)
mkdir build
cd build

# Run CMake to generate the build files
export VCPKG_ROOT=$HOME/vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake

# Build the executable
cmake --build .