cmake_minimum_required(VERSION 3.22)
project(AbyssEvolution LANGUAGES CXX)

option(ABYSS_BUILD_GAME "Build the raylib desktop application" OFF)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(abyss_core STATIC
    src/simulation.cpp src/boids.cpp src/ocean.cpp src/steering.cpp src/geometry.cpp src/combat.cpp
    src/evolution.cpp src/progress.cpp src/resources.cpp)
target_include_directories(abyss_core PUBLIC include)
target_compile_features(abyss_core PUBLIC cxx_std_20)

include(CTest)
if(BUILD_TESTING)
    add_executable(abyss_tests tests/simulation_test.cpp)
    target_link_libraries(abyss_tests PRIVATE abyss_core)
    add_executable(abyss_playthrough tests/playthrough.cpp)
    target_link_libraries(abyss_playthrough PRIVATE abyss_core)
    foreach(test_case IN ITEMS simulation_tick vector_math seeded_world world_bounds player_movement
                               brute_force_neighbors boids_separation boids_alignment boids_cohesion schooling_tick
                               feeding_growth feeding_contention food_regeneration long_running_world
                               colony_lifecycle leader_succession ocean_zones hunting_and_fleeing predation_contention
                               shared_evolution colony_controls deep_survival bite_geometry cooperative_combat
                               shared_resources forage_reservations)
        add_test(NAME ${test_case} COMMAND abyss_tests ${test_case})
    endforeach()
    add_test(NAME normal_playthrough COMMAND abyss_playthrough)
    add_test(NAME alternate_playthrough COMMAND abyss_playthrough 73 1550)
endif()

if(ABYSS_BUILD_GAME)
    enable_language(C)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()

    FetchContent_Declare(raylib
        URL https://codeload.github.com/raysan5/raylib/tar.gz/c1ab645ca298a2801097931d1079b10ff7eb9df8
        URL_HASH SHA256=be3443c3fb97f7cbd18ae3f0ea2a73e6c1486128df33b639dce7e44070fc285d
        TLS_VERIFY TRUE
    )
    FetchContent_MakeAvailable(raylib)

    add_executable(abyss src/main.cpp src/renderer.cpp src/ui.cpp)
    target_link_libraries(abyss PRIVATE abyss_core raylib)
endif()
