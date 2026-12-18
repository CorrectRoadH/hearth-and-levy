# TreeGen as a native library. It needs nothing but a C++ 23 compiler, and can be built on its own:
#   cmake -S native/treegen -B native/build-treegen && cmake --build native/build-treegen --config Release
cmake_minimum_required(VERSION 3.28)
project(treegen VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# All the work, as C++. Only the library itself and the comparison use it.
file(GLOB_RECURSE TREEGEN_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.hpp)
list(FILTER TREEGEN_SOURCES EXCLUDE REGEX "src/api\\.cpp$")
add_library(treegen_core STATIC ${TREEGEN_SOURCES})
target_include_directories(treegen_core PUBLIC include src)
if(MSVC)
  target_compile_options(treegen_core PUBLIC /permissive- /utf-8 /MP /fp:precise /bigobj PRIVATE /W4)
else()
  target_compile_options(treegen_core PUBLIC -ffp-contract=off PRIVATE -Wall -Wextra)
endif()

# The library that programs load, with nothing but the functions of treegen.h.
add_library(treegen SHARED src/api.cpp include/treegen/treegen.h)
target_include_directories(treegen PUBLIC include)
target_compile_definitions(treegen PRIVATE TG_BUILD)
set_target_properties(treegen PROPERTIES CXX_VISIBILITY_PRESET hidden)
target_link_libraries(treegen PRIVATE treegen_core)
if(MSVC)
  target_compile_options(treegen PRIVATE /W4)
endif()

option(TREEGEN_SAMPLES "Build the samples" ${PROJECT_IS_TOP_LEVEL})
if(TREEGEN_SAMPLES)
  add_executable(grow samples/grow.c)
  target_link_libraries(grow PRIVATE treegen)
endif()

option(TREEGEN_TESTS "Build the comparison with the JavaScript version" ${PROJECT_IS_TOP_LEVEL})
if(TREEGEN_TESTS)
  add_executable(test_treegen tests/test_treegen.cpp)
  target_link_libraries(test_treegen PRIVATE treegen_core)
endif()
