set(UPNPC_BUILD_STATIC ON CACHE BOOL "Build static library")
set(UPNPC_BUILD_SHARED OFF CACHE BOOL "Build shared library")
set(UPNPC_BUILD_TESTS OFF CACHE BOOL "Build test executables")

# Warning/security fixes live in the PrivacyDataCoin-Project submodule forks
# (see contrib/pdc-fixes/README.md). Do not file(COPY) into submodule trees —
# that dirties the working tree and makes git describe append -dirty.

add_subdirectory(zlib)
add_subdirectory(db)
add_subdirectory(ethereum)
add_subdirectory(randomx)
set_property(TARGET randomx PROPERTY FOLDER "contrib")
if(TARGET randomx-tests)
  set_property(TARGET randomx-tests randomx-codegen randomx-benchmark PROPERTY EXCLUDE_FROM_ALL TRUE)
  set_property(TARGET randomx-tests randomx-codegen randomx-benchmark PROPERTY EXCLUDE_FROM_DEFAULT_BUILD TRUE)
  set_property(TARGET randomx-tests randomx-codegen randomx-benchmark PROPERTY FOLDER "unused")
endif()

if(MSVC)
  # Keep these C/C++ disables off ml64. MASM reports A4018 for /wd.
  foreach(_pdc_rx_wd /wd4067 /wd4101 /wd4244 /wd4267 /wd4996)
    target_compile_options(randomx PRIVATE
      $<$<COMPILE_LANGUAGE:C>:${_pdc_rx_wd}>
      $<$<COMPILE_LANGUAGE:CXX>:${_pdc_rx_wd}>)
  endforeach()
  unset(_pdc_rx_wd)
elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
  # Language-scoped options: C-only flags must not be passed to the C++ compiler.
  target_compile_options(randomx PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-Wno-strict-prototypes>
    -Wno-unused-function -Wno-sign-compare -Wno-type-limits
    -Wno-ignored-qualifiers -Wno-implicit-fallthrough -Wno-unknown-warning-option)
else()
  target_compile_options(randomx PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-Wno-strict-prototypes -Wno-discarded-qualifiers>
    -Wno-unused-function -Wno-unused-but-set-variable -Wno-sign-compare
    -Wno-type-limits -Wno-implicit-fallthrough)
endif()

if(USE_BITCOIN_SECP256K1_FOR_ECDSA)
  option(SECP256K1_BUILD_BENCHMARK "Build benchmarks." OFF)
  option(SECP256K1_BUILD_TESTS "Build tests." OFF)
  option(SECP256K1_BUILD_EXHAUSTIVE_TESTS "Build exhaustive tests." OFF)
  option(SECP256K1_BUILD_CTIME_TESTS "Build constant-time tests." OFF)
  option(SECP256K1_BUILD_EXAMPLES "Build examples." OFF)
  set_property(GLOBAL PROPERTY CTEST_TARGETS_ADDED 1)

  if(STATIC)
    set(SECP256K1_DISABLE_SHARED ON CACHE BOOL "Disable shared library for secp256k1")
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static libraries by default" FORCE) 
  endif()
  add_subdirectory(bitcoin-secp256k1)
  set_property(TARGET secp256k1 PROPERTY FOLDER "contrib")
  set_property(TARGET secp256k1_precomputed PROPERTY FOLDER "contrib")
endif()

if( NOT DISABLE_TOR)
  add_subdirectory(tor-connect)
endif()


if(CMAKE_SYSTEM_NAME STREQUAL "iOS" OR CMAKE_SYSTEM_NAME STREQUAL "Android")
  message("excluded upnp support for IOS build")
  return()
endif()

add_subdirectory(miniupnp/miniupnpc)

if(ENABLE_ZMQ)
  # libzmq is MPL-2.0, not PDC's MIT license. The submodule tree keeps its own LICENSE.
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/zeromq/CMakeLists.txt")
    message(FATAL_ERROR "ZeroMQ submodule missing; run: git submodule update --init contrib/zeromq")
  endif()

  # Scope libzmq's generic options so BUILD_TESTS does not change PDC's test build.
  function(add_pdc_zeromq)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    # CMake 4+ rejects libzmq's cmake_minimum_required(< 3.5); allow configure.
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    set(BUILD_SHARED OFF)
    set(BUILD_STATIC ON)
    set(BUILD_TESTS OFF)
    set(ZMQ_BUILD_TESTS OFF)
    set(ENABLE_DRAFTS OFF)
    set(ENABLE_CURVE OFF)
    set(WITH_LIBSODIUM OFF)
    set(WITH_LIBBSD OFF)
    set(WITH_OPENPGM OFF)
    set(WITH_NORM OFF)
    set(WITH_VMCI OFF)
    set(WITH_PERF_TOOL OFF)
    set(WITH_DOC OFF)
    set(WITH_DOCS OFF)
    set(ENABLE_CPACK OFF)
    set(ENABLE_PRECOMPILED OFF)

    # Apple libc already provides strlcpy/strnlen; check_cxx_symbol_exists often
    # fails under modern SDKs and then libzmq emits conflicting static wrappers.
    # Also force kqueue: empty POLLER cache from a prior failed configure would
    # otherwise wipe a normal-scope default during libzmq's set(... CACHE ...).
    if(APPLE)
      set(POLLER "kqueue" CACHE STRING "Choose polling system for I/O threads" FORCE)
      # API poller only supports poll|select (not kqueue).
      set(API_POLLER "select" CACHE STRING "Choose polling system for zmq_poll(er)_*" FORCE)
      set(ZMQ_HAVE_STRLCPY 1)
      set(HAVE_STRNLEN 1)
    endif()

    add_subdirectory(zeromq EXCLUDE_FROM_ALL)
  endfunction()
  add_pdc_zeromq()
  set_property(TARGET libzmq-static PROPERTY FOLDER "contrib")
endif()

set_property(TARGET libminiupnpc-static PROPERTY FOLDER "contrib")
set_property(TARGET zlibstatic PROPERTY FOLDER "contrib")
set_property(TARGET mdbx PROPERTY FOLDER "contrib")
set_property(TARGET lmdb PROPERTY FOLDER "contrib")

if( NOT DISABLE_TOR)
  set_property(TARGET tor-connect PROPERTY FOLDER "contrib")
endif()

set_property(TARGET upnpc-static mdbx_chk mdbx_copy mdbx_dump mdbx_load mdbx_stat PROPERTY FOLDER "unused")

if(MSVC)
  #set_property(TARGET ntdll_extra_target PROPERTY FOLDER "unused")
endif()


if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  target_compile_options(libminiupnpc-static PRIVATE
    -Wno-undef -Wno-unused-result -Wno-unused-value -Wno-implicit-fallthrough
    -Wno-ignored-qualifiers -Wno-unknown-warning-option)
  # zlib 1.3.1 uses ANSI prototypes; keep only residual noise filters if any remain.
  target_compile_options(zlibstatic PRIVATE
    -Wno-undef -Wno-unused-result -Wno-unused-value -Wno-implicit-fallthrough
    -Wno-ignored-qualifiers -Wno-unknown-warning-option)
elseif(NOT MSVC)
  target_compile_options(libminiupnpc-static PRIVATE
    -Wno-undef -Wno-unused-result -Wno-unused-value -Wno-implicit-fallthrough)
  target_compile_options(zlibstatic PRIVATE
    -Wno-undef -Wno-unused-result -Wno-unused-value -Wno-implicit-fallthrough)
endif()
