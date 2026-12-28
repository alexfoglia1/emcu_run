cmake_minimum_required(VERSION 3.21)
project(emcu-run LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()

if(NOT TARGET EMCU)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../core" core)
endif()

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(Threads REQUIRED)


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

target_link_libraries(emcu-run PRIVATE EMCU OpenGL::GL glfw Threads::Threads)
if(WIN32)
    target_link_libraries(emcu-run PRIVATE winmm)
endif()
