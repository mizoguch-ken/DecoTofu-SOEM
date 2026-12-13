cmake_minimum_required(VERSION 3.28)
project(DECOTOFUSOEM VERSION 2.0.0 LANGUAGES C)

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

set(SOEM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/SOEM" CACHE PATH "Path to SOEM source tree")
set(SOEM_BUILD_DIR "${SOEM_DIR}/build" CACHE PATH "Path to SOEM build directory")
option(DECOTOFUSOEM_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(DECOTOFU_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/decotofusoem_version.h.in"
  "${DECOTOFU_GENERATED_DIR}/decotofusoem_version.h"
  @ONLY
)

set(DECOTOFU_WPCAP_LIB_DIR "")
if(WIN32)
  set(OS "win32")
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|aarch64|arm64)$")
    message(FATAL_ERROR "Windows ARM64 is not supported because bundled WinPcap/Npcap libraries are only provided for x86 and x64.")
  elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(DECOTOFU_WPCAP_LIB_DIR "${SOEM_DIR}/oshw/win32/wpcap/Lib/x64")
  elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(DECOTOFU_WPCAP_LIB_DIR "${SOEM_DIR}/oshw/win32/wpcap/Lib")
  else()
    message(FATAL_ERROR "Unsupported pointer size (${CMAKE_SIZEOF_VOID_P}) on Windows.")
  endif()
  set(OS_COMMON_LIBS wpcap Packet Ws2_32 Winmm)
elseif(UNIX AND NOT APPLE)
  set(OS "linux")
  set(OS_COMMON_LIBS pthread rt)
elseif(APPLE)
  set(OS "macosx")
  set(OS_COMMON_LIBS pthread pcap)
  # --version-script is a GNU ld / ELF linker option. macOS links with Mach-O
  # ld, which rejects it, so the generated ELF export map (decotofusoem.map,
  # built from decotofu/decotofusoem.exports) cannot be used here. jnr-ffi
  # dlopens this library and resolves names by lookup, so exporting every
  # defined symbol is sufficient - no hiding is applied.
  # To hide symbols on macOS instead, keep a Mach-O list file (one plain
  # symbol per line, C names prefixed with '_') and pass
  #   -Wl,-exported_symbols_list,${LIST}
  # via target_link_options().
endif()

if(UNIX)
  include(CMakePushCheckState)
  include(CheckSymbolExists)
  cmake_push_check_state(RESET)
  set(CMAKE_REQUIRED_DEFINITIONS -D_GNU_SOURCE)
  set(CMAKE_REQUIRED_LIBRARIES pthread)
  check_symbol_exists(pthread_tryjoin_np "pthread.h" DECOTOFUSOEM_HAVE_PTHREAD_TRYJOIN_NP)
  check_symbol_exists(pthread_timedjoin_np "pthread.h" DECOTOFUSOEM_HAVE_PTHREAD_TIMEDJOIN_NP)
  check_symbol_exists(pthread_clockjoin_np "pthread.h" DECOTOFUSOEM_HAVE_PTHREAD_CLOCKJOIN_NP)
  cmake_pop_check_state()
endif()

message(STATUS "OS is ${OS}")

find_library(SOEM_LIBRARY_DEFAULT
  NAMES soem
  PATHS "${SOEM_BUILD_DIR}"
  NO_DEFAULT_PATH
)
find_library(SOEM_LIBRARY_RELEASE
  NAMES soem
  PATHS "${SOEM_BUILD_DIR}/Release" "${SOEM_BUILD_DIR}"
  NO_DEFAULT_PATH
)
find_library(SOEM_LIBRARY_RELWITHDEBINFO
  NAMES soem
  PATHS "${SOEM_BUILD_DIR}/RelWithDebInfo" "${SOEM_BUILD_DIR}/Release" "${SOEM_BUILD_DIR}"
  NO_DEFAULT_PATH
)
find_library(SOEM_LIBRARY_MINSIZEREL
  NAMES soem
  PATHS "${SOEM_BUILD_DIR}/MinSizeRel" "${SOEM_BUILD_DIR}/Release" "${SOEM_BUILD_DIR}"
  NO_DEFAULT_PATH
)
find_library(SOEM_LIBRARY_DEBUG
  NAMES soem
  PATHS "${SOEM_BUILD_DIR}/Debug" "${SOEM_BUILD_DIR}"
  NO_DEFAULT_PATH
)
if(NOT SOEM_LIBRARY_DEFAULT
   AND NOT SOEM_LIBRARY_RELEASE
   AND NOT SOEM_LIBRARY_RELWITHDEBINFO
   AND NOT SOEM_LIBRARY_MINSIZEREL
   AND NOT SOEM_LIBRARY_DEBUG)
  message(FATAL_ERROR
    "Could not find SOEM static library in '${SOEM_BUILD_DIR}'. "
    "Build SOEM first or set -DSOEM_BUILD_DIR=<path>.")
endif()

add_library(soem_static STATIC IMPORTED)
if(SOEM_LIBRARY_DEFAULT)
  set_target_properties(soem_static PROPERTIES IMPORTED_LOCATION "${SOEM_LIBRARY_DEFAULT}")
endif()
if(SOEM_LIBRARY_RELEASE)
  set_target_properties(soem_static PROPERTIES IMPORTED_LOCATION_RELEASE "${SOEM_LIBRARY_RELEASE}")
endif()
if(SOEM_LIBRARY_RELWITHDEBINFO)
  set_target_properties(soem_static PROPERTIES IMPORTED_LOCATION_RELWITHDEBINFO "${SOEM_LIBRARY_RELWITHDEBINFO}")
endif()
if(SOEM_LIBRARY_MINSIZEREL)
  set_target_properties(soem_static PROPERTIES IMPORTED_LOCATION_MINSIZEREL "${SOEM_LIBRARY_MINSIZEREL}")
endif()
if(SOEM_LIBRARY_DEBUG)
  set_target_properties(soem_static PROPERTIES IMPORTED_LOCATION_DEBUG "${SOEM_LIBRARY_DEBUG}")
endif()

set(DECOTOFU_BUILD_INCLUDE_DIRS
  "${CMAKE_CURRENT_SOURCE_DIR}/decotofu"
  "${DECOTOFU_GENERATED_DIR}"
  "${SOEM_DIR}/include"
  "${SOEM_BUILD_DIR}/include"
  "${SOEM_DIR}/osal"
  "${SOEM_DIR}/osal/${OS}"
  "${SOEM_DIR}/oshw/${OS}"
)
if(WIN32)
  list(APPEND DECOTOFU_BUILD_INCLUDE_DIRS
    "${SOEM_DIR}/oshw/win32/wpcap/Include"
  )
endif()

set(DECOTOFU_COMMON_COMPILE_DEFS
  $<$<C_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>
  DECOTOFUSOEM_CMAKE_CONFIGURED=1
  DECOTOFUSOEM_VERSION_STRING="${PROJECT_VERSION}"
)
if(DECOTOFUSOEM_HAVE_PTHREAD_TRYJOIN_NP)
  list(APPEND DECOTOFU_COMMON_COMPILE_DEFS DECOTOFUSOEM_HAVE_PTHREAD_TRYJOIN_NP=1)
endif()
if(DECOTOFUSOEM_HAVE_PTHREAD_TIMEDJOIN_NP)
  list(APPEND DECOTOFU_COMMON_COMPILE_DEFS DECOTOFUSOEM_HAVE_PTHREAD_TIMEDJOIN_NP=1)
endif()
if(DECOTOFUSOEM_HAVE_PTHREAD_CLOCKJOIN_NP)
  list(APPEND DECOTOFU_COMMON_COMPILE_DEFS DECOTOFUSOEM_HAVE_PTHREAD_CLOCKJOIN_NP=1)
endif()

set(DECOTOFU_WARNING_FLAGS
  $<$<C_COMPILER_ID:MSVC>:/W3 $<$<BOOL:${DECOTOFUSOEM_WARNINGS_AS_ERRORS}>:/WX>>
  $<$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<C_COMPILER_ID:AppleClang>>:-Wall -Wextra $<$<BOOL:${DECOTOFUSOEM_WARNINGS_AS_ERRORS}>:-Werror>>
)

# decotofu/decotofusoem.exports is the single list of names this library hands
# out: the shim functions in decotofu/decotofusoem.c plus the SOEM functions
# linked statically from soem.lib / libsoem.a and re-exported. jnr-ffi resolves
# them by name on the JVM side, so the list is an ABI. The platform specific
# export maps are generated from it here, keeping Windows and ELF in sync.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/decotofu/decotofusoem.exports" DECOTOFU_EXPORTS
     REGEX "^[A-Za-z_][A-Za-z0-9_]*$")
list(LENGTH DECOTOFU_EXPORTS DECOTOFU_EXPORT_COUNT)
if(DECOTOFU_EXPORT_COUNT EQUAL 0)
  message(FATAL_ERROR "decotofu/decotofusoem.exports contains no valid symbol names")
endif()
message(STATUS "decotofusoem exports ${DECOTOFU_EXPORT_COUNT} symbols")
# The list is read at configure time, so changing it has to re-run CMake.
set_property(DIRECTORY APPEND PROPERTY
             CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/decotofu/decotofusoem.exports")

set(DECOTOFU_DEF "")
set(DECOTOFU_MAP "")
if(WIN32)
  set(DECOTOFU_DEF_CONTENT "EXPORTS\n")
  foreach(symbol IN LISTS DECOTOFU_EXPORTS)
    string(APPEND DECOTOFU_DEF_CONTENT "\t${symbol}\n")
  endforeach()
  set(DECOTOFU_DEF "${CMAKE_CURRENT_BINARY_DIR}/decotofusoem.def")
  file(CONFIGURE OUTPUT "${DECOTOFU_DEF}" CONTENT "${DECOTOFU_DEF_CONTENT}" @ONLY)
elseif(UNIX AND NOT APPLE)
  set(DECOTOFU_MAP_CONTENT "{\n  global:\n")
  foreach(symbol IN LISTS DECOTOFU_EXPORTS)
    string(APPEND DECOTOFU_MAP_CONTENT "    ${symbol};\n")
  endforeach()
  string(APPEND DECOTOFU_MAP_CONTENT "  local:\n    *;\n};\n")
  set(DECOTOFU_MAP "${CMAKE_CURRENT_BINARY_DIR}/decotofusoem.map")
  file(CONFIGURE OUTPUT "${DECOTOFU_MAP}" CONTENT "${DECOTOFU_MAP_CONTENT}" @ONLY)
endif()

set(DECOTOFU_SOURCES
  decotofu/decotofusoem.c
)

add_library(decotofusoem SHARED
  ${DECOTOFU_SOURCES}
  ${DECOTOFU_DEF}
)

if(UNIX)
  target_link_libraries(decotofusoem PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,soem_static>" ${OS_COMMON_LIBS})
else()
  target_link_libraries(decotofusoem PRIVATE soem_static ${OS_COMMON_LIBS})
endif()

if(WIN32)
  target_link_directories(decotofusoem PRIVATE "${DECOTOFU_WPCAP_LIB_DIR}")
endif()

target_compile_definitions(decotofusoem PRIVATE ${DECOTOFU_COMMON_COMPILE_DEFS})
target_compile_options(decotofusoem PRIVATE ${DECOTOFU_WARNING_FLAGS})

if(UNIX AND NOT APPLE)
  target_link_options(decotofusoem PRIVATE "-Wl,--version-script=${DECOTOFU_MAP}")
  set_target_properties(decotofusoem PROPERTIES LINK_DEPENDS "${DECOTOFU_MAP}")
endif()

target_include_directories(decotofusoem PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/decotofu>
  $<BUILD_INTERFACE:${DECOTOFU_GENERATED_DIR}>
  $<BUILD_INTERFACE:${SOEM_DIR}/include>
  $<BUILD_INTERFACE:${SOEM_BUILD_DIR}/include>
  $<BUILD_INTERFACE:${SOEM_DIR}/osal>
  $<BUILD_INTERFACE:${SOEM_DIR}/osal/${OS}>
  $<BUILD_INTERFACE:${SOEM_DIR}/oshw/${OS}>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/decotofusoem>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/decotofusoem/soem>
)
if(WIN32)
  target_include_directories(decotofusoem PUBLIC
    $<BUILD_INTERFACE:${SOEM_DIR}/oshw/win32/wpcap/Include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/decotofusoem/soem/wpcap>
  )
endif()

install(TARGETS decotofusoem
  EXPORT decotofusoemTargets
  RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
  LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)
install(FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/decotofu/decotofusoem.h"
  "${DECOTOFU_GENERATED_DIR}/decotofusoem_version.h"
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/decotofusoem"
)
install(FILES
  "${SOEM_DIR}/include/soem/ec_base.h"
  "${SOEM_DIR}/include/soem/ec_coe.h"
  "${SOEM_DIR}/include/soem/ec_config.h"
  "${SOEM_DIR}/include/soem/ec_dc.h"
  "${SOEM_DIR}/include/soem/ec_eoe.h"
  "${SOEM_DIR}/include/soem/ec_foe.h"
  "${SOEM_DIR}/include/soem/ec_main.h"
  "${SOEM_DIR}/include/soem/ec_print.h"
  "${SOEM_DIR}/include/soem/ec_soe.h"
  "${SOEM_DIR}/include/soem/ec_type.h"
  "${SOEM_DIR}/include/soem/soem.h"
  "${SOEM_BUILD_DIR}/include/soem/ec_options.h"
  "${SOEM_DIR}/osal/osal.h"
  "${SOEM_DIR}/osal/${OS}/osal_defs.h"
  "${SOEM_DIR}/oshw/${OS}/nicdrv.h"
  "${SOEM_DIR}/oshw/${OS}/oshw.h"
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/decotofusoem/soem"
)
if(WIN32)
  install(DIRECTORY
    "${SOEM_DIR}/oshw/win32/wpcap/Include/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/decotofusoem/soem/wpcap"
    FILES_MATCHING PATTERN "*.h"
  )
endif()
install(EXPORT decotofusoemTargets
  FILE decotofusoemTargets.cmake
  NAMESPACE decotofusoem::
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/decotofusoem"
)
configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/decotofusoemConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/decotofusoemConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/decotofusoem"
)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/decotofusoemConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}"
  COMPATIBILITY SameMajorVersion
)
install(FILES
  "${CMAKE_CURRENT_BINARY_DIR}/decotofusoemConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/decotofusoemConfigVersion.cmake"
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/decotofusoem"
)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    add_executable(test_decotofusoem_unit
      tests/test_decotofusoem_unit.c
    )
    target_include_directories(test_decotofusoem_unit PRIVATE ${DECOTOFU_BUILD_INCLUDE_DIRS})
    if(WIN32)
      target_link_directories(test_decotofusoem_unit PRIVATE "${DECOTOFU_WPCAP_LIB_DIR}")
    endif()
    target_link_libraries(test_decotofusoem_unit PRIVATE soem_static ${OS_COMMON_LIBS})
    target_compile_definitions(test_decotofusoem_unit PRIVATE ${DECOTOFU_COMMON_COMPILE_DEFS})
    target_compile_options(test_decotofusoem_unit PRIVATE ${DECOTOFU_WARNING_FLAGS})
    add_test(NAME decotofusoem_unit COMMAND test_decotofusoem_unit)

    add_executable(test_decotofusoem_abi
      tests/test_decotofusoem_abi.c
    )
    target_link_libraries(test_decotofusoem_abi PRIVATE decotofusoem)
    if(UNIX)
      target_link_libraries(test_decotofusoem_abi PRIVATE ${CMAKE_DL_LIBS})
    endif()
    target_compile_definitions(test_decotofusoem_abi PRIVATE
      ${DECOTOFU_COMMON_COMPILE_DEFS}
      DECOTOFUSOEM_EXPORTS_PATH="${CMAKE_CURRENT_SOURCE_DIR}/decotofu/decotofusoem.exports"
      DECOTOFUSOEM_EXPORT_COUNT=${DECOTOFU_EXPORT_COUNT}
      DECOTOFUSOEM_LIBRARY_NAME="$<TARGET_FILE_NAME:decotofusoem>"
      DECOTOFUSOEM_LIBRARY_PATH="$<TARGET_FILE:decotofusoem>"
    )
    target_compile_options(test_decotofusoem_abi PRIVATE ${DECOTOFU_WARNING_FLAGS})
    add_test(NAME decotofusoem_abi COMMAND test_decotofusoem_abi)
  endif()
endif()
