cmake_minimum_required(VERSION 3.16)
project(pdc_pqc_experiment LANGUAGES CXX)

find_package(OpenSSL 3.5 REQUIRED COMPONENTS Crypto)
enable_testing()

# Bundled gtest still probes TR1 tuples; modern libc++ only has std::tuple.
set(GTEST_HAS_TR1_TUPLE 0 CACHE BOOL "" FORCE)
add_compile_definitions(GTEST_HAS_TR1_TUPLE=0 GTEST_USE_OWN_TR1_TUPLE=0)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../gtest" "${CMAKE_CURRENT_BINARY_DIR}/gtest")

add_executable(pqc_mldsa65_tests mldsa65_tests.cpp)
target_compile_features(pqc_mldsa65_tests PRIVATE cxx_std_17)
target_include_directories(pqc_mldsa65_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../gtest/include")
target_link_libraries(pqc_mldsa65_tests PRIVATE gtest_main OpenSSL::Crypto)
add_test(NAME pqc_mldsa65_tests COMMAND pqc_mldsa65_tests)

add_executable(pqc_slh_dsa_shake128s_tests slh_dsa_shake128s_tests.cpp)
target_compile_features(pqc_slh_dsa_shake128s_tests PRIVATE cxx_std_17)
target_include_directories(pqc_slh_dsa_shake128s_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../gtest/include")
target_link_libraries(pqc_slh_dsa_shake128s_tests PRIVATE gtest_main OpenSSL::Crypto)
add_test(NAME pqc_slh_dsa_shake128s_tests COMMAND pqc_slh_dsa_shake128s_tests)
