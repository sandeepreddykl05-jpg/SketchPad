cmake_minimum_required(VERSION 3.16)
project(SketchPad VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SKETCHPAD_BUILD_APP "Build the Qt GUI application" ON)
option(SKETCHPAD_BUILD_TESTS "Build the unit tests" ON)
option(SKETCHPAD_ENABLE_ASAN "Build with AddressSanitizer + UBSan" OFF)

if(SKETCHPAD_ENABLE_ASAN AND NOT MSVC)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# ---- SketchCore: sibling checkout if present, otherwise fetched from GitHub ----------
set(SKETCHCORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../SketchCore" CACHE PATH "Path to a SketchCore checkout")
if(NOT TARGET sketchcore)
  set(SKETCHCORE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  if(EXISTS "${SKETCHCORE_DIR}/CMakeLists.txt")
    add_subdirectory("${SKETCHCORE_DIR}" sketchcore-build)
  else()
    include(FetchContent)
    FetchContent_Declare(sketchcore
      GIT_REPOSITORY https://github.com/sandeepreddykl05-jpg/SketchCore.git  # <-- edit me
      GIT_TAG main)
    FetchContent_MakeAvailable(sketchcore)
  endif()
endif()

# ---- GUI-independent library: commands, document, JSON save/load ---------------------
add_library(sketchpad_lib
  src/Commands.cpp
  src/Document.cpp
  src/Json.cpp
  src/SketchIO.cpp)
target_include_directories(sketchpad_lib PUBLIC include)
target_link_libraries(sketchpad_lib PUBLIC sketchcore)
if(MSVC)
  target_compile_options(sketchpad_lib PRIVATE /W4)
else()
  target_compile_options(sketchpad_lib PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

# ---- Tests ---------------------------------------------------------------------------
if(SKETCHPAD_BUILD_TESTS)
  enable_testing()
  find_package(GTest QUIET)
  if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
  endif()

  add_executable(sketchpad_tests
    tests/test_commands.cpp
    tests/test_json.cpp
    tests/test_io.cpp)
  target_link_libraries(sketchpad_tests PRIVATE sketchpad_lib GTest::gtest_main)

  include(GoogleTest)
  gtest_discover_tests(sketchpad_tests)
endif()

# ---- Qt application (optional: skipped with a notice if Qt is not installed) --------
if(SKETCHPAD_BUILD_APP)
  find_package(Qt6 QUIET COMPONENTS Widgets)
  if(NOT Qt6_FOUND)
    find_package(Qt5 5.15 QUIET COMPONENTS Widgets)
  endif()

  if(Qt6_FOUND OR Qt5_FOUND)
    set(CMAKE_AUTOMOC ON)
    add_executable(sketchpad
      app/main.cpp
      app/MainWindow.cpp
      app/MainWindow.hpp
      app/CanvasWidget.cpp
      app/CanvasWidget.hpp)
    target_include_directories(sketchpad PRIVATE app)
    if(Qt6_FOUND)
      target_link_libraries(sketchpad PRIVATE sketchpad_lib Qt6::Widgets)
    else()
      target_link_libraries(sketchpad PRIVATE sketchpad_lib Qt5::Widgets)
    endif()
  else()
    message(WARNING "Qt not found: building only the library and tests. "
                    "Install Qt 6 (or Qt 5.15) or pass -DSKETCHPAD_BUILD_APP=OFF to silence this.")
  endif()
endif()
