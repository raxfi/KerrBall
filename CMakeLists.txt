cmake_minimum_required(VERSION 3.16)
project(KerrBall LANGUAGES CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenMP REQUIRED)

list(APPEND CMAKE_PREFIX_PATH "/home/rafal/SFML-3.0.2")
find_package(SFML 3 COMPONENTS Graphics Window System REQUIRED)

add_executable(kerrball main.cpp)

target_link_libraries(kerrball PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
    OpenMP::OpenMP_CXX
)

if(MSVC)
    target_compile_options(kerrball PRIVATE $<$<CONFIG:Release>:/O2>)
else()
    target_compile_options(kerrball PRIVATE $<$<CONFIG:Release>:-O3 -march=native>)
endif()
