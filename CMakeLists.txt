cmake_minimum_required(VERSION 3.21)

project(Lumen VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6.7 links Apple's AGL framework, which the macOS 26 SDK removed. Pre-seeding
# Qt's lookup with OpenGL.framework stops it falling back to "-framework AGL".
if(APPLE AND NOT IOS)
    find_library(WrapOpenGL_AGL NAMES OpenGL)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Network Quick QuickControls2 Test)
qt_standard_project_setup(REQUIRES 6.6)

enable_testing()

add_subdirectory(src/core)
add_subdirectory(src/sim)
add_subdirectory(src/platform)
add_subdirectory(app)

# The tools and tests are programs for the Mac and Linux; on iOS each would be an app of its own.
if(NOT IOS)
    add_subdirectory(tools)
    add_subdirectory(tests)
endif()
