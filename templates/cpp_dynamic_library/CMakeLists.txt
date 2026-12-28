cmake_minimum_required(VERSION 3.22)
project(_PRODUCT-NAME-SYMBOL_ LANGUAGES CXX)

if(NOT REFLEX_DIR)
    set(REFLEX_DIR "_REFLEX-PATH_")
endif()

find_package(Reflex REQUIRED CONFIG PATHS "${REFLEX_DIR}/cmake" NO_DEFAULT_PATH)

reflex_add_target(_PRODUCT-NAME-SYMBOL_ TYPE DYNAMIC_LIBRARY SOURCES code/entry.cpp code/api.cpp code/api.h)
reflex_target_set_cpp_standard(_PRODUCT-NAME-SYMBOL_ cxx20)
reflex_target_set_runtime_library(_PRODUCT-NAME-SYMBOL_ static DEBUG_CONFIGS Debug)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(_PRODUCT-NAME-SYMBOL_ PRIVATE Reflex::Common Reflex::TargetDynamicLibrary)
else()
    target_link_libraries(_PRODUCT-NAME-SYMBOL_ PRIVATE Reflex::TargetDynamicLibrary Reflex::Common)
endif()

if(WIN32)
    reflex_target_set_rtti(_PRODUCT-NAME-SYMBOL_ OFF)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    reflex_target_set_apple_deployment_target(_PRODUCT-NAME-SYMBOL_ 10.15)
    reflex_target_set_macos_exported_symbols(_PRODUCT-NAME-SYMBOL_ "${CMAKE_CURRENT_SOURCE_DIR}/macos/exports.txt")
    target_link_libraries(_PRODUCT-NAME-SYMBOL_ PRIVATE
        "-framework Cocoa"
        "-framework CoreFoundation"
        "-framework DiskArbitration"
        "-framework Network"
        "-framework Security")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    reflex_target_set_linux_exported_symbols(_PRODUCT-NAME-SYMBOL_ "${CMAKE_CURRENT_SOURCE_DIR}/linux/exports.map")
else()
    message(FATAL_ERROR "This template supports Windows, macOS, and Linux.")
endif()
