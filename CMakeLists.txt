cmake_minimum_required(VERSION 3.21)
set(CMAKE_TOOLCHAIN_FILE "C:/Users/alex1/git/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "vcpkg toolchain")
set(VCPKG_TARGET_TRIPLET "x64-windows" CACHE STRING "vcpkg triplet")
project(emcu-run LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)

set(SOURCES
    src/include/cputhread.h
	src/include/bootloader.h
    src/include/joypad.h

    src/cputhread.cpp
    src/joypad.cpp
    src/main.cpp
)

add_executable(emcu-run ${SOURCES})
target_include_directories(emcu-run PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/include")
target_include_directories(emcu-run PRIVATE
    "C:/Users/alex1/git/emcu/core/src/include"
)

if(WIN32)
    add_custom_command(TARGET emcu-run POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "C:/Users/alex1/git/emcu/core/build/$<CONFIG>/EMCU.dll" "$<TARGET_FILE_DIR:emcu-run>"
        VERBATIM)
endif()
target_link_libraries(emcu-run PRIVATE
    "C:/Users/alex1/git/vcpkg/installed/x64-windows/lib/OpenGL32.Lib"
    "C:/Users/alex1/git/emcu/core/build/$<CONFIG>/EMCU.lib"
    OpenGL::GL
    user32
    gdi32
)
