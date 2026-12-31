cmake_minimum_required(VERSION 3.28)
project(KerrBall LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT MINGW)
    find_package(OpenMP REQUIRED)
endif()

if(WIN32)
    include(FetchContent)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(SFML_BUILD_AUDIO OFF CACHE BOOL "" FORCE)
    set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 3.0.2
        GIT_SHALLOW ON
        EXCLUDE_FROM_ALL
        SYSTEM
    )
    FetchContent_MakeAvailable(SFML)
else()
    list(APPEND CMAKE_PREFIX_PATH "/home/rafal/SFML-3.0.2")
    find_package(SFML 3 COMPONENTS Graphics Window System REQUIRED)
endif()

add_executable(kerrball
    src/main.cpp
    src/differential.cpp
    src/math.cpp
    src/camera.cpp
    src/renderer.cpp
    src/graphics.cpp
)

target_include_directories(kerrball PRIVATE include)

target_link_libraries(kerrball PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
)

if(MINGW)
    target_compile_options(kerrball PRIVATE -fopenmp -fwrapv)
    target_link_options(kerrball PRIVATE -fopenmp -static -static-libgcc -static-libstdc++)
else()
    target_link_libraries(kerrball PRIVATE OpenMP::OpenMP_CXX)
endif()

if(MSVC)
    target_compile_options(kerrball PRIVATE $<$<CONFIG:Release>:/O2>)
elseif(CMAKE_CROSSCOMPILING)
    target_compile_options(kerrball PRIVATE -fwrapv $<$<CONFIG:Release>:-O3 -march=x86-64-v2>)
else()
    target_compile_options(kerrball PRIVATE -fwrapv $<$<CONFIG:Release>:-O3 -march=native>)
endif()

if(UNIX AND NOT APPLE)
    set_target_properties(kerrball PROPERTIES
        BUILD_RPATH "/home/rafal/SFML-3.0.2/lib"
    )
    target_link_options(kerrball PRIVATE "-Wl,--disable-new-dtags")
endif()
