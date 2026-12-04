cmake_minimum_required(VERSION 3.16)

project(DataStructurePacman VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(NEBULA_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/sdk/nebula")
set(NSE_SDK_LIB "" CACHE FILEPATH "Unsealed Nebula SDK static archive")

add_library(pacman_core_lib STATIC
    ds/DotLinkedList.cpp
    ds/GridGraph.cpp
    ds/SkillTree.cpp
    game/Leaderboard.cpp
    game/PacmanGame.cpp
)

target_include_directories(pacman_core_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    "${NEBULA_SDK_DIR}/include"
)

if(MSVC)
    target_compile_options(pacman_core_lib PRIVATE /W4 /permissive- /EHs-c- /GR-)
else()
    target_compile_options(pacman_core_lib PRIVATE
        -Wall -Wextra -Wpedantic -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections
    )
endif()

if(EMSCRIPTEN)
    add_executable(pacman_wasm bridge/PacmanExports.cpp)
    target_link_libraries(pacman_wasm PRIVATE
        pacman_core_lib
        "${NSE_SDK_LIB}"
    )
    target_compile_options(pacman_wasm PRIVATE -Wall -Wextra -Wpedantic -fno-exceptions -fno-rtti)
    target_link_options(pacman_wasm PRIVATE
        --no-entry
        -O3
        -sWASM=1
        -sALLOW_MEMORY_GROWTH=1
        -sINITIAL_MEMORY=2097152
        -sMODULARIZE=1
        -sEXPORT_ES6=1
        -sENVIRONMENT=web
        -sFILESYSTEM=0
        "-sEXPORTED_RUNTIME_METHODS=HEAP32,HEAPF32,HEAPU8,UTF8ToString,stringToUTF8,lengthBytesUTF8"
        "-sEXPORTED_FUNCTIONS=_malloc,_free,_pac_init,_pac_reset,_pac_input_direction,_pac_tick,_pac_entity_count,_pac_positions_ptr,_pac_colors_ptr,_pac_flags_ptr,_pac_grid_width,_pac_grid_height,_pac_score,_pac_lives,_pac_dots_left,_pac_alive,_pac_won,_pac_skill_mask,_pac_cross_wall_charges,_pac_unbeatable_remaining,_pac_skill_tree_count,_pac_skill_tree_depth,_pac_skill_tree_leaf_count,_pac_lb_init_default,_pac_lb_add,_pac_lb_count,_pac_lb_name,_pac_lb_score"
        -sERROR_ON_UNDEFINED_SYMBOLS=1
    )
    set_target_properties(pacman_wasm PROPERTIES
        OUTPUT_NAME "pacman_core"
        SUFFIX ".js"
    )
else()
    add_executable(pacman main.cpp ui/ConsoleUI.cpp)
    target_link_libraries(pacman PRIVATE pacman_core_lib "${NSE_SDK_LIB}")

    add_executable(pacman_tests tests/test_main.cpp)
    target_link_libraries(pacman_tests PRIVATE pacman_core_lib "${NSE_SDK_LIB}")
endif()
