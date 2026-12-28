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
find_package(Threads REQUIRED)

if(WIN32)
    include(FetchContent)

    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4
        GIT_SHALLOW TRUE
    )

    FetchContent_MakeAvailable(glfw)
else()
    find_package(glfw3 REQUIRED)
endif()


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
