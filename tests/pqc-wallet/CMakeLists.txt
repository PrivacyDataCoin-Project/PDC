cmake_minimum_required(VERSION 3.16)
project(pdc_wallet_envelope_experiment LANGUAGES CXX)

find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)
enable_testing()

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../gtest" "${CMAKE_CURRENT_BINARY_DIR}/gtest")
add_executable(wallet_envelope_tests wallet_envelope.cpp wallet_envelope_tests.cpp)
target_compile_features(wallet_envelope_tests PRIVATE cxx_std_17)
target_include_directories(wallet_envelope_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../gtest/include")
target_link_libraries(wallet_envelope_tests PRIVATE gtest_main OpenSSL::Crypto)
add_test(NAME wallet_envelope_tests COMMAND wallet_envelope_tests)
