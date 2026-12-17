cmake_minimum_required(VERSION 3.22)
project(AbyssEvolution LANGUAGES CXX)

option(ABYSS_BUILD_GAME "Build the raylib desktop application" OFF)
if(APPLE AND ABYSS_BUILD_GAME)
    # Objective-C++ for the macOS Dock icon (src/macos_dock_icon.mm); enabled at top level so its rules apply.
    enable_language(OBJCXX)
endif()
option(ABYSS_SANITIZER_PREFIX "Use a fixed prefix for the full-ocean sanitizer playthrough checks" OFF)
if(ABYSS_SANITIZER_PREFIX AND (CMAKE_BUILD_TYPE STREQUAL "Release" OR NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize="))
    message(FATAL_ERROR "ABYSS_SANITIZER_PREFIX is for sanitizer builds only")
endif()
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Threads REQUIRED)

add_library(abyss_core STATIC
    src/simulation.cpp src/boids.cpp src/ocean.cpp src/steering.cpp src/geometry.cpp src/combat.cpp
    src/evolution.cpp src/progress.cpp src/resources.cpp src/state.cpp src/thread_pool.cpp src/portable_math.cpp
    src/hunting.cpp src/basin.cpp)
target_link_libraries(abyss_core PRIVATE Threads::Threads)
target_include_directories(abyss_core PUBLIC include)
target_compile_features(abyss_core PUBLIC cxx_std_20)
# Separate multiply/add rounding is part of the sequential reference.
# Use the same policy for callers that compute simulation inputs or use inline math.
target_compile_options(abyss_core PUBLIC
    $<$<COMPILE_LANG_AND_ID:CXX,AppleClang,Clang,GNU>:-ffp-contract=off>
    $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/fp:precise>
    $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/utf-8>)

include(CTest)
add_executable(abyss_benchmark benchmarks/benchmark.cpp)
target_link_libraries(abyss_benchmark PRIVATE abyss_core)
if(BUILD_TESTING)
    add_executable(abyss_optimization_tests tests/optimization_test.cpp)
    target_include_directories(abyss_optimization_tests PRIVATE src)
    target_link_libraries(abyss_optimization_tests PRIVATE abyss_core)
    add_executable(abyss_tests tests/simulation_test.cpp)
    target_link_libraries(abyss_tests PRIVATE abyss_core)
    add_executable(abyss_synth_tests tests/synth_test.cpp)
    target_include_directories(abyss_synth_tests PRIVATE src)
    target_link_libraries(abyss_synth_tests PRIVATE abyss_core)
    add_test(NAME synth_clips COMMAND abyss_synth_tests)
    set_tests_properties(synth_clips PROPERTIES LABELS functional)
    add_executable(abyss_settings_tests tests/settings_test.cpp src/settings.cpp)
    target_include_directories(abyss_settings_tests PRIVATE src)
    target_compile_features(abyss_settings_tests PRIVATE cxx_std_20)
    add_test(NAME settings_file COMMAND abyss_settings_tests)
    set_tests_properties(settings_file PROPERTIES LABELS functional)
    add_executable(abyss_playthrough tests/playthrough.cpp)
    target_link_libraries(abyss_playthrough PRIVATE abyss_core Threads::Threads)
    foreach(test_case IN ITEMS simulation_tick vector_math portable_trigonometry world_bounds player_movement
                                brute_force_neighbors boids_forces schooling_tick foraging_tether
                                feeding_contention food_regeneration exact_ratios long_shot_bites health_capacity leviathan_crowding cooperative_combat
                                swallow_contention wild_food_chain lethal_predation predator_targeting predator_lunge leviathan_lunge pack_hunt wild_responses species_signatures
                                predator_digestion opening_nursery
                                sprint_stamina sprint_bite spread_transition unfed_school_survives automatic_birth birth_cap school_capacity_scaling school_capacity_growth_beyond_thirty large_school_moves growth_and_size
                                growth_diminishes feeding_combo school_spacing wild_wall_turns trait_effects ocean_zones wildlife_replenishment
                                ocean_basin school_follows_canyon school_rests_on_wall hotspot_layout hotspot_patrol ecology_resources victory_and_continuation leviathan_return long_running_world bite_geometry
                                feeding_stamina frenzy_lifecycle frenzy_defense burst_trait)
        add_test(NAME ${test_case} COMMAND abyss_tests ${test_case})
        set_tests_properties(${test_case} PROPERTIES LABELS functional)
    endforeach()
    add_test(NAME seeded_world COMMAND abyss_tests seeded_world)
    set_tests_properties(seeded_world PROPERTIES LABELS replay)
    set(playthrough_prefix 0)
    if(ABYSS_SANITIZER_PREFIX)
        set(playthrough_prefix 1200)
    endif()
    # Run the three backends in lockstep so they share one exact brute oracle per seed.
    add_test(NAME normal_playthrough COMMAND abyss_playthrough 20261130 all 4 ${playthrough_prefix})
    add_test(NAME alternate_playthrough COMMAND abyss_playthrough 73 all 4 ${playthrough_prefix})
    set(playthrough_timeout 2400)
    if(ABYSS_SANITIZER_PREFIX)
        set(playthrough_timeout 3600)
    endif()
    set_tests_properties(normal_playthrough alternate_playthrough PROPERTIES
        LABELS playthrough TIMEOUT ${playthrough_timeout})
    foreach(strategy IN ITEMS still circle patrol dive)
        add_test(NAME novice_${strategy} COMMAND abyss_playthrough --novice ${strategy})
        set_tests_properties(novice_${strategy} PROPERTIES LABELS novice TIMEOUT 3600)
    endforeach()
    add_test(NAME lunge_evasion COMMAND abyss_playthrough --evasion)
    set_tests_properties(lunge_evasion PROPERTIES LABELS novice)
    foreach(test_case IN ITEMS grid equivalence pool switch)
        set(optimization_args)
        if(test_case STREQUAL "equivalence" AND CMAKE_CXX_FLAGS MATCHES "-fsanitize=thread")
            list(APPEND optimization_args --tsan-prefix)
        endif()
        add_test(NAME optimization_${test_case} COMMAND abyss_optimization_tests ${test_case} ${optimization_args})
        set_tests_properties(optimization_${test_case} PROPERTIES LABELS optimization TIMEOUT 180)
    endforeach()
    # Sanitizers run the exact full-population brute comparison too.
    set_tests_properties(optimization_equivalence PROPERTIES TIMEOUT 1800)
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

    if(WIN32)
        enable_language(RC)
    else()
        enable_language(ASM)
    endif()
    include(cmake/EmbedAssets.cmake)
    add_executable(abyss src/main.cpp src/renderer.cpp src/postfx.cpp src/art_texture.cpp src/creature_art.cpp src/prop_art.cpp src/terrain.cpp src/creature_rig.cpp src/creatures.cpp src/landmarks.cpp src/ui.cpp
        src/feedback.cpp src/audio.cpp src/demo.cpp src/guide.cpp src/settings.cpp src/pause_menu.cpp "${embedded_source}")
    if(APPLE)
        # The Dock ignores window icons of a plain executable; a small Objective-C++ file sets it at run time.
        target_sources(abyss PRIVATE src/macos_dock_icon.mm)
        set_target_properties(abyss PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON)
        target_link_libraries(abyss PRIVATE "-framework AppKit")
    endif()
    if(WIN32)
        target_sources(abyss PRIVATE cmake/abyss.manifest src/embedded_resource.cpp)
        if(MSVC)
            # Keep the shared argc/argv main while linking as a GUI application.
            set_target_properties(abyss PROPERTIES WIN32_EXECUTABLE TRUE)
            target_link_options(abyss PRIVATE /ENTRY:mainCRTStartup)
        endif()
    endif()
    target_include_directories(abyss PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(abyss PRIVATE abyss_core raylib)
    # Developer tool: offline contact sheets of the artwork through the real drawing code (not part of the game or CTest).
    add_executable(abyss_art_sheet EXCLUDE_FROM_ALL tools/art/art_sheet.cpp src/art_texture.cpp src/creature_art.cpp
        src/prop_art.cpp src/creature_rig.cpp "${embedded_source}")
    target_include_directories(abyss_art_sheet PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" src)
    target_link_libraries(abyss_art_sheet PRIVATE abyss_core raylib)
endif()

# ---------------------------------------------------------------------------
# Optional API documentation (Doxygen + Graphviz).
# Only added when Doxygen is found, so plain builds never depend on it.
find_package(Doxygen QUIET OPTIONAL_COMPONENTS dot)
if(DOXYGEN_FOUND)
    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} "${CMAKE_SOURCE_DIR}/Doxyfile"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Generating API documentation with Doxygen into build/docs/html"
        VERBATIM
        USES_TERMINAL)
endif()
