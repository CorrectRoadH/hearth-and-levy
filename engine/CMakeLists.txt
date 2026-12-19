cmake_minimum_required(VERSION 3.28)
project(iso VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Headers and the shader compiler come from the Vulkan SDK. The library itself only needs the driver.
find_package(Vulkan REQUIRED)
find_program(SLANGC slangc HINTS $ENV{VULKAN_SDK}/Bin $ENV{VULKAN_SDK}/bin REQUIRED)

add_library(iso_options INTERFACE)
if(MSVC)
  target_compile_options(iso_options INTERFACE /W4 /permissive- /utf-8 /MP /fp:precise /arch:AVX2
                         $<$<CONFIG:Release>:/GL>)
  target_link_options(iso_options INTERFACE $<$<CONFIG:Release>:/LTCG>)
  target_compile_definitions(iso_options INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(iso_options INTERFACE -Wall -Wextra -mavx2 -mfma -ffp-contract=off)
endif()

include(cmake/Shaders.cmake)

file(GLOB_RECURSE ISO_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.hpp)
add_library(iso SHARED ${ISO_SOURCES} include/iso/iso.h)
target_include_directories(iso PUBLIC include PRIVATE src ${Vulkan_INCLUDE_DIRS})
target_compile_definitions(iso PRIVATE ISO_BUILD VK_NO_PROTOTYPES VK_USE_PLATFORM_WIN32_KHR)
target_link_libraries(iso PRIVATE iso_options)
iso_embed_shaders(iso)

option(ISO_PATH_TESTS "Build the optional offscreen hardware path tracing check" OFF)
if(ISO_PATH_TESTS)
  enable_testing()
  add_executable(test_iso_paths tests/path_quality.cpp)
  target_link_libraries(test_iso_paths PRIVATE iso iso_options)
  add_test(NAME iso_paths COMMAND test_iso_paths)
  set_tests_properties(iso_paths PROPERTIES SKIP_RETURN_CODE 77)
endif()
