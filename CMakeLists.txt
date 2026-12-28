cmake_minimum_required(VERSION 3.20)
project(LainFunSimCore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(LainFunSimCore STATIC
    Source/LainFunSimCore/Private/PhysicsConfig.cpp
    Source/LainFunSimCore/Private/JsonConfigLoader.cpp
    Source/LainFunSimCore/Private/BallPhysics.cpp
    Source/LainFunSimCore/Private/PlayerKinematics.cpp
    Source/LainFunSimCore/Private/PassAndShot.cpp
    Source/LainFunSimCore/Private/PhysicalDefense.cpp
    Source/LainFunSimCore/Private/GoalkeeperAI.cpp
    Source/LainFunSimCore/Private/TacticalAI.cpp
    Source/LainFunSimCore/Private/MatchRules.cpp
    Source/LainFunSimCore/Private/ReplayRecorder.cpp
    Source/LainFunSimCore/Private/MatchSimulation.cpp
)

target_include_directories(LainFunSimCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/LainFunSimCore/Public
)

if(MSVC)
    target_compile_options(LainFunSimCore PRIVATE /W4)
else()
    target_compile_options(LainFunSimCore PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(sim_cli Tools/sim_cli/main.cpp)
target_link_libraries(sim_cli PRIVATE LainFunSimCore)
if(MSVC)
    target_compile_options(sim_cli PRIVATE /W4)
else()
    target_compile_options(sim_cli PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

function(add_sim_test TEST_NAME TEST_SRC)
    add_executable(${TEST_NAME} ${TEST_SRC})
    target_link_libraries(${TEST_NAME} PRIVATE LainFunSimCore)
    if(MSVC)
        target_compile_options(${TEST_NAME} PRIVATE /W4)
    else()
        target_compile_options(${TEST_NAME} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME} ${CMAKE_CURRENT_SOURCE_DIR}/Data)
endfunction()

add_sim_test(test_ball_physics Tests/test_ball_physics.cpp)
add_sim_test(test_kinematics_feel Tests/test_kinematics_feel.cpp)
add_sim_test(test_pass_shot_pa2 Tests/test_pass_shot_pa2.cpp)
add_sim_test(test_defense_matchup Tests/test_defense_matchup.cpp)
add_sim_test(test_goalkeeper_v62 Tests/test_goalkeeper_v62.cpp)
add_sim_test(test_rules_offside Tests/test_rules_offside.cpp)
add_sim_test(test_full_match_11v11 Tests/test_full_match_11v11.cpp)
