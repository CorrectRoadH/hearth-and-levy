cmake_minimum_required(VERSION 3.28)
project(hearth_and_levy VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# The portable Windows build carries the C++ runtime in each module.
# Keep allocations and destruction inside the exporting DLL's C API.
if(MSVC AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
if(NOT WIN32)
  # Libraries travel beside the executable, as they do on Windows.
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  set(CMAKE_BUILD_RPATH_USE_ORIGIN ON)
  set(CMAKE_BUILD_RPATH "$ORIGIN")
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
  add_link_options(-static-libstdc++ -static-libgcc -Wl,--exclude-libs,ALL)
  if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
  endif()
endif()
include(CTest)

# Independent shared libraries. Each can also be configured as a standalone project.
add_subdirectory(engine)
add_subdirectory(treegen)
add_subdirectory(game)
