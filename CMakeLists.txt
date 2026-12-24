cmake_minimum_required(VERSION 3.24)
project(dynomite_sdl VERSION 0.1.0 LANGUAGES C CXX)

if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The Windows target requires a 64-bit toolchain.")
endif()

option(DYNOMITE_FETCH_SDL "Download SDL2 when an installed package is unavailable" ON)
include(FetchContent)
find_package(SDL2 2.0.18 CONFIG QUIET)

if(NOT TARGET SDL2::SDL2)
    if(NOT DYNOMITE_FETCH_SDL)
        message(FATAL_ERROR "SDL2 was not found. Set SDL2_DIR or enable DYNOMITE_FETCH_SDL.")
    endif()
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

FetchContent_Declare(stb_image
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7
)
FetchContent_MakeAvailable(stb_image)
add_library(image_decoder STATIC src/stb_image.c)
target_include_directories(image_decoder SYSTEM PUBLIC "${stb_image_SOURCE_DIR}")

add_library(image_loader STATIC src/image_loader.cpp)
target_compile_features(image_loader PUBLIC cxx_std_17)
target_include_directories(image_loader PUBLIC src)
target_link_libraries(image_loader PUBLIC SDL2::SDL2 PRIVATE image_decoder)

set(tinyxml2_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(tinyxml2_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(tinyxml2
    GIT_REPOSITORY https://github.com/leethomason/tinyxml2.git
    GIT_TAG 321ea883b7190d4e85cae5512a12e5eaa8f8731f
)
FetchContent_MakeAvailable(tinyxml2)

add_library(sexy_desc_parser STATIC
    third_party/sexyappframework/DescParser.cpp
    third_party/sexyappframework/DataElement.cpp)
target_compile_features(sexy_desc_parser PUBLIC cxx_std_17)
target_include_directories(sexy_desc_parser PUBLIC third_party/sexyappframework)
target_link_libraries(sexy_desc_parser PUBLIC SDL2::SDL2)

add_library(text_resources STATIC src/bitmap_font.cpp src/properties.cpp src/text_renderer.cpp)
target_link_libraries(text_resources PUBLIC image_loader PRIVATE tinyxml2::tinyxml2 sexy_desc_parser)

add_library(platform_loop STATIC src/platform_loop.cpp)
target_compile_features(platform_loop PUBLIC cxx_std_17)
target_include_directories(platform_loop PUBLIC src)
target_link_libraries(platform_loop PUBLIC SDL2::SDL2)

add_library(sexy_ui STATIC third_party/sexyappframework/UiWidgets.cpp)
target_compile_features(sexy_ui PUBLIC cxx_std_17)
target_include_directories(sexy_ui PUBLIC third_party/sexyappframework)
target_link_libraries(sexy_ui PUBLIC SDL2::SDL2)

add_library(intro_menu_state STATIC src/intro_menu_state.cpp)
target_compile_features(intro_menu_state PUBLIC cxx_std_17)
target_include_directories(intro_menu_state PUBLIC src)

add_library(stomped_catalog STATIC src/stomped_catalog.cpp src/stomped_levels.cpp)
target_link_libraries(stomped_catalog PUBLIC image_loader)

add_library(egg_flight STATIC src/egg_flight.cpp)
target_link_libraries(egg_flight PUBLIC stomped_catalog)

add_library(egg_resolution STATIC src/egg_resolution.cpp)
target_link_libraries(egg_resolution PUBLIC stomped_catalog)

add_library(egg_effects STATIC src/egg_effects.cpp)
target_link_libraries(egg_effects PUBLIC image_loader)

add_library(egg_queue STATIC src/egg_queue.cpp third_party/sexyappframework/LegacyMTRand.cpp)
target_include_directories(egg_queue PUBLIC third_party/sexyappframework)
target_link_libraries(egg_queue PUBLIC stomped_catalog)

add_library(stomped_progress STATIC src/stomped_progress.cpp)
target_link_libraries(stomped_progress PUBLIC stomped_catalog)

add_library(timed_bonuses STATIC src/timed_bonuses.cpp)
target_link_libraries(timed_bonuses PUBLIC egg_resolution)

add_library(stomped_score STATIC src/stomped_score.cpp)
target_link_libraries(stomped_score PUBLIC egg_resolution)

add_library(stomped_pressure STATIC src/stomped_pressure.cpp)
target_link_libraries(stomped_pressure PUBLIC stomped_catalog)

add_library(ui_bridge STATIC src/ui_bridge.cpp src/title_preview.cpp src/menu_preview.cpp src/stomped_picker.cpp
    src/stomped_board_preview.cpp)
target_link_libraries(ui_bridge PUBLIC sexy_ui text_resources)
target_link_libraries(ui_bridge PUBLIC intro_menu_state stomped_catalog egg_flight egg_resolution egg_effects egg_queue stomped_progress timed_bonuses stomped_score stomped_pressure)

add_executable(dynomite-sdl src/main.cpp)
target_compile_features(dynomite-sdl PRIVATE cxx_std_17)
target_compile_definitions(dynomite-sdl PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(dynomite-sdl PRIVATE text_resources platform_loop ui_bridge)

if(MSVC)
    target_compile_options(dynomite-sdl PRIVATE /W4 /permissive-)
    target_compile_options(image_loader PRIVATE /W4 /permissive-)
    target_compile_options(text_resources PRIVATE /W4 /permissive-)
    target_compile_options(sexy_desc_parser PRIVATE /W4 /permissive-)
    target_compile_options(platform_loop PRIVATE /W4 /permissive-)
    target_compile_options(sexy_ui PRIVATE /W4 /permissive-)
    target_compile_options(ui_bridge PRIVATE /W4 /permissive-)
    target_compile_options(intro_menu_state PRIVATE /W4 /permissive-)
    target_compile_options(stomped_catalog PRIVATE /W4 /permissive-)
    target_compile_options(egg_flight PRIVATE /W4 /permissive-)
    target_compile_options(egg_resolution PRIVATE /W4 /permissive-)
    target_compile_options(egg_effects PRIVATE /W4 /permissive-)
    target_compile_options(egg_queue PRIVATE /W4 /permissive-)
    target_compile_options(stomped_progress PRIVATE /W4 /permissive-)
    target_compile_options(timed_bonuses PRIVATE /W4 /permissive-)
    target_compile_options(stomped_score PRIVATE /W4 /permissive-)
    target_compile_options(stomped_pressure PRIVATE /W4 /permissive-)
else()
    target_compile_options(dynomite-sdl PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(image_loader PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(text_resources PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(sexy_desc_parser PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(platform_loop PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(sexy_ui PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(ui_bridge PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(intro_menu_state PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(stomped_catalog PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(egg_flight PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(egg_resolution PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(egg_effects PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(egg_queue PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(stomped_progress PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(timed_bonuses PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(stomped_score PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(stomped_pressure PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME platform-smoke COMMAND dynomite-sdl --smoke-test)
    set_tests_properties(platform-smoke PROPERTIES TIMEOUT 15)
    add_executable(image-loader-test tests/image_loader_test.cpp)
    target_link_libraries(image-loader-test PRIVATE image_loader)
    add_test(NAME image-loader COMMAND image-loader-test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(image-loader PROPERTIES TIMEOUT 15)
    add_executable(text-resources-test tests/text_resources_test.cpp)
    target_compile_definitions(text-resources-test PRIVATE SDL_MAIN_HANDLED)
    target_link_libraries(text-resources-test PRIVATE text_resources sexy_desc_parser)
    add_test(NAME text-resources COMMAND text-resources-test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(text-resources PROPERTIES TIMEOUT 15)
    add_executable(platform-loop-test tests/platform_loop_test.cpp)
    target_compile_definitions(platform-loop-test PRIVATE SDL_MAIN_HANDLED)
    target_link_libraries(platform-loop-test PRIVATE platform_loop)
    add_test(NAME platform-loop COMMAND platform-loop-test)
    set_tests_properties(platform-loop PROPERTIES TIMEOUT 15)
    add_executable(ui-bridge-test tests/ui_bridge_test.cpp)
    target_compile_definitions(ui-bridge-test PRIVATE SDL_MAIN_HANDLED)
    target_link_libraries(ui-bridge-test PRIVATE ui_bridge)
    add_test(NAME ui-bridge COMMAND ui-bridge-test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(ui-bridge PROPERTIES TIMEOUT 15)
    add_executable(intro-menu-state-test tests/intro_menu_state_test.cpp)
    target_link_libraries(intro-menu-state-test PRIVATE intro_menu_state)
    add_test(NAME intro-menu-state COMMAND intro-menu-state-test)
    set_tests_properties(intro-menu-state PROPERTIES TIMEOUT 15)
    add_executable(stomped-catalog-test tests/stomped_catalog_test.cpp)
    target_link_libraries(stomped-catalog-test PRIVATE stomped_catalog)
    add_test(NAME stomped-catalog COMMAND stomped-catalog-test "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(stomped-catalog PROPERTIES TIMEOUT 15)
    add_executable(stomped-levels-test tests/stomped_levels_test.cpp)
    target_link_libraries(stomped-levels-test PRIVATE stomped_catalog)
    add_test(NAME stomped-levels COMMAND stomped-levels-test)
    set_tests_properties(stomped-levels PROPERTIES TIMEOUT 15)
    add_executable(egg-flight-test tests/egg_flight_test.cpp)
    target_link_libraries(egg-flight-test PRIVATE egg_flight)
    add_test(NAME egg-flight COMMAND egg-flight-test)
    set_tests_properties(egg-flight PROPERTIES TIMEOUT 15)
    add_executable(egg-resolution-test tests/egg_resolution_test.cpp)
    target_link_libraries(egg-resolution-test PRIVATE egg_resolution)
    add_test(NAME egg-resolution COMMAND egg-resolution-test)
    set_tests_properties(egg-resolution PROPERTIES TIMEOUT 15)
    add_executable(egg-queue-test tests/egg_queue_test.cpp)
    target_link_libraries(egg-queue-test PRIVATE egg_queue)
    add_test(NAME egg-queue COMMAND egg-queue-test)
    set_tests_properties(egg-queue PROPERTIES TIMEOUT 15)
    add_executable(stomped-progress-test tests/stomped_progress_test.cpp)
    target_link_libraries(stomped-progress-test PRIVATE stomped_progress)
    add_test(NAME stomped-progress COMMAND stomped-progress-test)
    set_tests_properties(stomped-progress PROPERTIES TIMEOUT 15)
    add_executable(lightbulb-bonus-test tests/lightbulb_bonus_test.cpp)
    target_link_libraries(lightbulb-bonus-test PRIVATE timed_bonuses egg_flight)
    add_test(NAME lightbulb-bonus COMMAND lightbulb-bonus-test)
    set_tests_properties(lightbulb-bonus PROPERTIES TIMEOUT 15)
    add_executable(stomped-score-test tests/stomped_score_test.cpp)
    target_link_libraries(stomped-score-test PRIVATE stomped_score)
    add_test(NAME stomped-score COMMAND stomped-score-test)
    set_tests_properties(stomped-score PROPERTIES TIMEOUT 15)
    add_executable(stomped-pressure-test tests/stomped_pressure_test.cpp)
    target_link_libraries(stomped-pressure-test PRIVATE stomped_pressure)
    add_test(NAME stomped-pressure COMMAND stomped-pressure-test)
    set_tests_properties(stomped-pressure PROPERTIES TIMEOUT 15)
    add_executable(timed-bonuses-test tests/timed_bonuses_test.cpp)
    target_link_libraries(timed-bonuses-test PRIVATE timed_bonuses stomped_score)
    add_test(NAME timed-bonuses COMMAND timed-bonuses-test)
    set_tests_properties(timed-bonuses PROPERTIES TIMEOUT 15)
    add_executable(egg-effects-test tests/egg_effects_test.cpp)
    target_link_libraries(egg-effects-test PRIVATE egg_effects)
    add_test(NAME egg-effects COMMAND egg-effects-test)
    set_tests_properties(egg-effects PROPERTIES TIMEOUT 15)
endif()

set(deploymentFiles "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb_image.LICENSE.txt"
    "${tinyxml2_SOURCE_DIR}/LICENSE.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sexyappframework/PopCap-Framework-LICENSE.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sexyappframework/SexyAppFramework-NOTICE.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sexyappframework/MTRand-LICENSE.txt")
if(WIN32 AND MINGW)
    get_filename_component(compilerDirectory "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(runtimeName IN ITEMS libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
        set(runtimeFile "${compilerDirectory}/${runtimeName}")
        if(NOT EXISTS "${runtimeFile}")
            message(FATAL_ERROR "MinGW runtime library was not found: ${runtimeFile}")
        endif()
        list(APPEND deploymentFiles "${runtimeFile}")
    endforeach()
endif()

get_target_property(SDL2_LIBRARY_TYPE SDL2::SDL2 TYPE)
if(WIN32 AND SDL2_LIBRARY_TYPE STREQUAL "SHARED_LIBRARY")
    list(APPEND deploymentFiles "$<TARGET_FILE:SDL2::SDL2>")
endif()
foreach(runtimeTarget IN ITEMS dynomite-sdl image-loader-test text-resources-test platform-loop-test ui-bridge-test intro-menu-state-test stomped-catalog-test stomped-levels-test egg-flight-test egg-resolution-test egg-queue-test stomped-progress-test lightbulb-bonus-test stomped-score-test stomped-pressure-test timed-bonuses-test egg-effects-test)
    if(TARGET ${runtimeTarget})
        add_custom_command(TARGET ${runtimeTarget} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${deploymentFiles} $<TARGET_FILE_DIR:${runtimeTarget}>
            VERBATIM
        )
    endif()
endforeach()
