cmake_minimum_required(VERSION 3.20)

project(warehouse_twin
    VERSION 0.1.0
    DESCRIPTION "Autonomous Warehouse Swarm & 3D AS/RS Digital Twin"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Single-config generators (Ninja, Makefiles) default to Release. Multi-config
# generators (Visual Studio) pick the configuration at build time instead.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(OpenGL REQUIRED)

# ---------------------------------------------------------------------------
# freeglut is vendored (third_party/freeglut) so a fresh checkout builds
# without a system package manager. Only the static library is needed.
# ---------------------------------------------------------------------------
set(FREEGLUT_BUILD_SHARED_LIBS OFF CACHE BOOL "Build freeglut shared library" FORCE)
set(FREEGLUT_BUILD_STATIC_LIBS ON  CACHE BOOL "Build freeglut static library" FORCE)
set(FREEGLUT_BUILD_DEMOS      OFF CACHE BOOL "Build freeglut demos" FORCE)
set(FREEGLUT_INSTALL_MAN_PAGES OFF CACHE BOOL "Install freeglut man pages" FORCE)

# freeglut 3.8 declares a minimum policy version older than CMake 4 supports.
# 3.5 is the lowest policy level accepted by CMake 4 and is sufficient here.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.0)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "Minimum policy version for old third-party projects" FORCE)
endif()

add_subdirectory(third_party/freeglut EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Main application
# ---------------------------------------------------------------------------
add_executable(warehouse_twin
    src/main.cpp
    src/app.cpp
    src/audio.cpp
    src/input.cpp
    src/picking.cpp
    src/render/camera.cpp
    src/render/draw_utils.cpp
    src/render/effects.cpp
    src/render/environment.cpp
    src/render/hud.cpp
    src/render/lighting.cpp
    src/render/robot_model.cpp
    src/render/textures.cpp
    src/render/truck_shader.cpp
    src/sim/grid.cpp
    src/sim/pathfinding.cpp
    src/sim/reservation.cpp
    src/sim/robot.cpp
    src/sim/tasks.cpp
    src/sim/stats.cpp
    src/sim/traffic.cpp
)

target_include_directories(warehouse_twin PRIVATE
    src
)

# Third-party headers are treated as system headers so their warnings do not
# drown out warnings from our own code.
target_include_directories(warehouse_twin SYSTEM PRIVATE
    third_party/freeglut/include
    third_party/stb
    third_party/miniaudio
)

target_link_libraries(warehouse_twin PRIVATE
    freeglut_static
    OpenGL::GL
    OpenGL::GLU
)

set_target_properties(warehouse_twin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Automatically copy the compiled executable to both build/Release/ and project root
# so whichever path the user or scripts launch, they run the latest binary.
add_custom_command(TARGET warehouse_twin POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/Release"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:warehouse_twin>
        "${CMAKE_BINARY_DIR}/Release/$<TARGET_FILE_NAME:warehouse_twin>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:warehouse_twin>
        "${CMAKE_SOURCE_DIR}/$<TARGET_FILE_NAME:warehouse_twin>"
)

if(WIN32)
    target_compile_definitions(warehouse_twin PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

if(MSVC)
    target_compile_options(warehouse_twin PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(warehouse_twin PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(warehouse_twin PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Tests (no GL context required)
# ---------------------------------------------------------------------------
option(WAREHOUSE_BUILD_TESTS "Build the small unit-test executables" ON)

if(WAREHOUSE_BUILD_TESTS)
    enable_testing()

    add_executable(fixed_timestep_test tests/test_fixed_timestep.cpp)
    target_include_directories(fixed_timestep_test PRIVATE src)
    set_target_properties(fixed_timestep_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(fixed_timestep_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(fixed_timestep_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME fixed_timestep COMMAND fixed_timestep_test)

    add_executable(grid_test
        tests/test_grid.cpp
        src/sim/grid.cpp
    )
    target_include_directories(grid_test PRIVATE src)
    set_target_properties(grid_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(grid_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(grid_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME grid COMMAND grid_test)

    add_executable(pathfinding_test
        tests/test_pathfinding.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
    )
    target_include_directories(pathfinding_test PRIVATE src)
    set_target_properties(pathfinding_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(pathfinding_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(pathfinding_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME pathfinding COMMAND pathfinding_test)

    add_executable(robot_test
        tests/test_robot.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
        src/sim/reservation.cpp
        src/sim/robot.cpp
    )
    target_include_directories(robot_test PRIVATE src)
    set_target_properties(robot_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(robot_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(robot_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME robot COMMAND robot_test)

    add_executable(tasks_test
        tests/test_tasks.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
        src/sim/reservation.cpp
        src/sim/robot.cpp
        src/sim/tasks.cpp
        src/sim/stats.cpp
        src/sim/traffic.cpp
    )
    target_include_directories(tasks_test PRIVATE src)
    set_target_properties(tasks_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(tasks_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(tasks_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME tasks COMMAND tasks_test)

    add_executable(reservation_test
        tests/test_reservation.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
        src/sim/reservation.cpp
        src/sim/robot.cpp
        src/sim/tasks.cpp
        src/sim/stats.cpp
        src/sim/traffic.cpp
    )
    target_include_directories(reservation_test PRIVATE src)
    set_target_properties(reservation_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(reservation_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(reservation_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME reservation COMMAND reservation_test)

    add_executable(camera_test
        tests/test_camera.cpp
    )
    target_include_directories(camera_test PRIVATE src)
    set_target_properties(camera_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(camera_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(camera_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME camera COMMAND camera_test)

    add_executable(lighting_test
        tests/test_lighting.cpp
    )
    target_include_directories(lighting_test PRIVATE src)
    set_target_properties(lighting_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(MSVC)
        target_compile_options(lighting_test PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(lighting_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME lighting COMMAND lighting_test)

    add_executable(audio_test
        tests/test_audio.cpp
        src/audio.cpp
    )
    target_include_directories(audio_test PRIVATE src)
    target_include_directories(audio_test SYSTEM PRIVATE third_party/miniaudio)
    set_target_properties(audio_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(WIN32)
        target_compile_definitions(audio_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    endif()
    if(MSVC)
        target_compile_options(audio_test PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(audio_test PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(audio_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME audio COMMAND audio_test)

    add_executable(picking_test
        tests/test_picking.cpp
        src/picking.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
        src/sim/reservation.cpp
        src/sim/robot.cpp
        src/sim/tasks.cpp
        src/sim/stats.cpp
        src/sim/traffic.cpp
    )
    target_include_directories(picking_test PRIVATE src)
    target_include_directories(picking_test SYSTEM PRIVATE third_party/freeglut/include)
    target_link_libraries(picking_test PRIVATE
        freeglut_static
        OpenGL::GL
        OpenGL::GLU
    )
    set_target_properties(picking_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(WIN32)
        target_compile_definitions(picking_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    endif()
    if(MSVC)
        target_compile_options(picking_test PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(picking_test PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(picking_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME picking COMMAND picking_test)

    add_executable(hud_test
        tests/test_hud.cpp
        src/render/hud.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
        src/sim/reservation.cpp
        src/sim/robot.cpp
        src/sim/tasks.cpp
        src/sim/stats.cpp
        src/sim/traffic.cpp
    )
    target_include_directories(hud_test PRIVATE src)
    target_include_directories(hud_test SYSTEM PRIVATE third_party/freeglut/include)
    target_link_libraries(hud_test PRIVATE
        freeglut_static
        OpenGL::GL
        OpenGL::GLU
    )
    set_target_properties(hud_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(WIN32)
        target_compile_definitions(hud_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    endif()
    if(MSVC)
        target_compile_options(hud_test PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(hud_test PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(hud_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME hud COMMAND hud_test)

    add_executable(effects_test
        tests/test_effects.cpp
        src/render/effects.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
        src/sim/reservation.cpp
        src/sim/robot.cpp
        src/sim/traffic.cpp
    )
    target_include_directories(effects_test PRIVATE src)
    target_include_directories(effects_test SYSTEM PRIVATE third_party/freeglut/include)
    target_link_libraries(effects_test PRIVATE
        freeglut_static
        OpenGL::GL
        OpenGL::GLU
    )
    set_target_properties(effects_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(WIN32)
        target_compile_definitions(effects_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    endif()
    if(MSVC)
        target_compile_options(effects_test PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(effects_test PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(effects_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME effects COMMAND effects_test)

    add_executable(charging_whatif_test
        tests/test_charging_whatif.cpp
        src/sim/grid.cpp
        src/sim/pathfinding.cpp
        src/sim/reservation.cpp
        src/sim/robot.cpp
        src/sim/tasks.cpp
        src/sim/stats.cpp
        src/sim/traffic.cpp
    )
    target_include_directories(charging_whatif_test PRIVATE src)
    set_target_properties(charging_whatif_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    if(WIN32)
        target_compile_definitions(charging_whatif_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    endif()
    if(MSVC)
        target_compile_options(charging_whatif_test PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(charging_whatif_test PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(charging_whatif_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME charging_whatif COMMAND charging_whatif_test)

endif()
