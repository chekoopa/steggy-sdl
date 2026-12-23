cmake_minimum_required(VERSION 3.24)
project(dynomite_sdl VERSION 0.1.0 LANGUAGES C CXX)

if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The Windows target requires a 64-bit toolchain.")
endif()

option(DYNOMITE_FETCH_SDL "Download SDL2 when an installed package is unavailable" ON)
find_package(SDL2 2.0.18 CONFIG QUIET)

if(NOT TARGET SDL2::SDL2)
    if(NOT DYNOMITE_FETCH_SDL)
        message(FATAL_ERROR "SDL2 was not found. Set SDL2_DIR or enable DYNOMITE_FETCH_SDL.")
    endif()
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-2.32.10
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(SDL2)
endif()

add_executable(dynomite-sdl src/main.cpp)
target_compile_features(dynomite-sdl PRIVATE cxx_std_17)
target_compile_definitions(dynomite-sdl PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(dynomite-sdl PRIVATE SDL2::SDL2)

if(MSVC)
    target_compile_options(dynomite-sdl PRIVATE /W4 /permissive-)
else()
    target_compile_options(dynomite-sdl PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32 AND MINGW)
    target_link_options(dynomite-sdl PRIVATE -static)
endif()

get_target_property(SDL2_LIBRARY_TYPE SDL2::SDL2 TYPE)
if(WIN32 AND SDL2_LIBRARY_TYPE STREQUAL "SHARED_LIBRARY")
    add_custom_command(TARGET dynomite-sdl POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:dynomite-sdl>
        VERBATIM
    )
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME platform-smoke COMMAND dynomite-sdl --smoke-test)
    set_tests_properties(platform-smoke PROPERTIES TIMEOUT 15)
endif()
