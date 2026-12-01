cmake_minimum_required(VERSION 3.16)
project(pdc_pqc_experiment LANGUAGES CXX)

find_package(OpenSSL 3.5 REQUIRED COMPONENTS Crypto)
enable_testing()

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../gtest" "${CMAKE_CURRENT_BINARY_DIR}/gtest")

add_executable(pqc_mldsa65_tests mldsa65_tests.cpp)
target_compile_features(pqc_mldsa65_tests PRIVATE cxx_std_17)
target_include_directories(pqc_mldsa65_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../gtest/include")
target_link_libraries(pqc_mldsa65_tests PRIVATE gtest_main OpenSSL::Crypto)

add_test(NAME pqc_mldsa65_tests COMMAND pqc_mldsa65_tests)
