cmake_minimum_required(VERSION 3.20)

project(Unweave VERSION 0.1.0 LANGUAGES CXX)



set(CMAKE_CXX_STANDARD 17)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
endif()



option(UNWEAVE_BUILD_GAME "Build the raylib game" OFF)

include(CTest)



add_library(unweave_core STATIC src/core/version.cpp src/core/model.cpp src/engine/movement.cpp

    src/algorithms/topology.cpp src/algorithms/generator.cpp src/algorithms/solver.cpp

    src/algorithms/composite_generator.cpp)

target_include_directories(unweave_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_compile_features(unweave_core PUBLIC cxx_std_17)

if(MSVC)

    target_compile_options(unweave_core PRIVATE /W4 /utf-8)

else()

    target_compile_options(unweave_core PRIVATE -Wall -Wextra -Wpedantic)

endif()



if(BUILD_TESTING)

    add_executable(unweave_search_tests tests/search_tests.cpp)

    target_link_libraries(unweave_search_tests PRIVATE unweave_core)

    foreach(test_case IN ITEMS optimal budgets limits canonical mechanisms hints composite)

        add_test(NAME search_${test_case} COMMAND unweave_search_tests ${test_case})

    endforeach()

    add_executable(unweave_special_tests tests/special_tests.cpp)

    target_link_libraries(unweave_special_tests PRIVATE unweave_core)

    foreach(test_case IN ITEMS reverse locks group conflicts exits combined configuration)

        add_test(NAME special_${test_case} COMMAND unweave_special_tests ${test_case})

    endforeach()

    add_executable(unweave_tests tests/core_smoke_test.cpp)

    target_link_libraries(unweave_tests PRIVATE unweave_core)

    add_test(NAME core_smoke COMMAND unweave_tests)

    add_executable(unweave_model_tests tests/model_tests.cpp)

    target_link_libraries(unweave_model_tests PRIVATE unweave_core)

    foreach(test_case IN ITEMS coordinates grid paths placement level state)

        add_test(NAME model_${test_case} COMMAND unweave_model_tests ${test_case})

    endforeach()

    add_executable(unweave_algorithm_tests tests/algorithm_tests.cpp)

    target_link_libraries(unweave_algorithm_tests PRIVATE unweave_core)

    foreach(test_case IN ITEMS graph dependencies constraints generation batch)

        add_test(NAME algorithms_${test_case} COMMAND unweave_algorithm_tests ${test_case})

    endforeach()

    add_executable(unweave_movement_tests tests/movement_tests.cpp)

    target_link_libraries(unweave_movement_tests PRIVATE unweave_core)

    foreach(test_case IN ITEMS straight turns self tail outside blocked sequence unsupported)

        add_test(NAME movement_${test_case} COMMAND unweave_movement_tests ${test_case})

    endforeach()

endif()



set(UNWEAVE_JSON_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/build/downloads/nlohmann/json.hpp" CACHE FILEPATH "Verified nlohmann/json 3.11.3 header")

if(NOT EXISTS "${UNWEAVE_JSON_HEADER}")

    get_filename_component(json_directory "${UNWEAVE_JSON_HEADER}" DIRECTORY)

    file(MAKE_DIRECTORY "${json_directory}")

    file(DOWNLOAD https://raw.githubusercontent.com/nlohmann/json/v3.11.3/single_include/nlohmann/json.hpp

        "${UNWEAVE_JSON_HEADER}" EXPECTED_HASH SHA256=9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6)

endif()

file(SHA256 "${UNWEAVE_JSON_HEADER}" json_hash)

if(NOT json_hash STREQUAL "9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6")

    message(FATAL_ERROR "nlohmann/json hash mismatch")

endif()

get_filename_component(json_directory "${UNWEAVE_JSON_HEADER}" DIRECTORY)

add_library(unweave_application STATIC src/application/game_controller.cpp src/application/storage.cpp src/application/quality.cpp src/application/algorithm_lab.cpp)

target_include_directories(unweave_application PRIVATE "${json_directory}")

target_link_libraries(unweave_application PUBLIC unweave_core)

if(BUILD_TESTING)

    add_executable(unweave_sandbox_tests tests/sandbox_tests.cpp)
    target_link_libraries(unweave_sandbox_tests PRIVATE unweave_application)
    target_compile_definitions(unweave_sandbox_tests PRIVATE UNWEAVE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME sandbox_session_isolation COMMAND unweave_sandbox_tests)
    add_test(NAME sandbox_generation_reliability COMMAND unweave_sandbox_tests generation)

    add_executable(unweave_lab_tests tests/lab_tests.cpp)
    target_link_libraries(unweave_lab_tests PRIVATE unweave_application)
    target_compile_definitions(unweave_lab_tests PRIVATE UNWEAVE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME lab_real_algorithms COMMAND unweave_lab_tests)
    add_executable(unweave_controller_tests tests/controller_tests.cpp)

    target_link_libraries(unweave_controller_tests PRIVATE unweave_application)

    add_test(NAME controller_transactions COMMAND unweave_controller_tests)

    add_executable(unweave_system_tests tests/system_tests.cpp)

    target_link_libraries(unweave_system_tests PRIVATE unweave_application)

    target_compile_definitions(unweave_system_tests PRIVATE UNWEAVE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

    foreach(test_case IN ITEMS resources scoring persistence corruption campaign background quality)

        add_test(NAME system_${test_case} COMMAND unweave_system_tests ${test_case})

    endforeach()

endif()



if(UNWEAVE_BUILD_GAME)

    enable_language(C)

    include(FetchContent)

    if(POLICY CMP0135)

        cmake_policy(SET CMP0135 NEW)

    endif()

    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(raylib

        URL https://codeload.github.com/raysan5/raylib/zip/refs/tags/5.5

        URL_HASH SHA256=00e8a7c85f7a5221e56ee8e4e1c6642b773eae73d29379a91c8ac5149e803f42)

    FetchContent_MakeAvailable(raylib)

    add_library(unweave_rendering STATIC src/rendering/prototype.cpp src/rendering/game_ui.cpp src/rendering/algorithm_lab_view.cpp src/rendering/sandbox_workspace.cpp)

    if(MSVC)

 target_compile_options(unweave_rendering PRIVATE /utf-8)

 target_compile_options(unweave_application PRIVATE /utf-8)

endif()

    target_link_libraries(unweave_rendering PUBLIC unweave_application raylib)
    if(WIN32)
        target_link_libraries(unweave_rendering PRIVATE imm32)
    endif()

    add_executable(unweave_game src/main.cpp)

    target_link_libraries(unweave_game PRIVATE unweave_rendering)

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/data")

        add_custom_command(TARGET unweave_game POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory

            "${CMAKE_CURRENT_SOURCE_DIR}/data" "$<TARGET_FILE_DIR:unweave_game>/data")

    endif()

    if(BUILD_TESTING)

        add_executable(unweave_render_tests tests/render_tests.cpp)

        target_link_libraries(unweave_render_tests PRIVATE unweave_rendering)

        add_test(NAME rendering_geometry COMMAND unweave_render_tests)
        add_executable(unweave_presentation_tests tests/presentation_tests.cpp)
        target_link_libraries(unweave_presentation_tests PRIVATE unweave_rendering)
        target_compile_definitions(unweave_presentation_tests PRIVATE UNWEAVE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
        add_test(NAME presentation_audio_theme COMMAND unweave_presentation_tests)

    endif()

endif()

