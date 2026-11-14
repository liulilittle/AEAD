cmake_minimum_required(VERSION 3.16)
project(aead_consumer C CXX)

# This project exists to prove the INSTALLED package is usable.  It does
# exactly what a downstream project does and nothing else -- no include paths
# beyond the exported ones, no library search paths, no in-tree knowledge.
#
# Measured gaps this file caught (process T98):
#   * the install tree had aeadTargets.cmake but no aeadConfig.cmake, so
#     `find_package(aead)` failed outright;
#   * CMake said VERSION 0.0.0 while aead_version.h said 1.0.0, so a consumer
#     requesting 1.0 was refused;
#   * install(EXPORT) named the C++ target `aead::aead_cxx` while the in-tree
#     alias and all documentation said `aead::cxx`;
#   * aead_VERSION was empty inside aeadConfig.cmake because PACKAGE_VERSION is
#     defined by the ConfigVersion file, not the Config file.

find_package(aead 1.0 REQUIRED)

if(NOT aead_VERSION VERSION_EQUAL "1.0.0")
    message(FATAL_ERROR
            "aead_VERSION is '${aead_VERSION}', expected 1.0.0 (CMake "
            "project version and aead_version.h must agree)")
endif()

# The C API.
add_executable(consumer_c main.c)
target_link_libraries(consumer_c PRIVATE aead::aead)

# The C++ header-only RAII wrapper, under the documented target name.
add_executable(consumer_cxx main.cpp)
target_link_libraries(consumer_cxx PRIVATE aead::cxx)

enable_testing()
add_test(NAME consumer_c COMMAND consumer_c)
add_test(NAME consumer_cxx COMMAND consumer_cxx)
