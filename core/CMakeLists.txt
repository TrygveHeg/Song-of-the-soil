cmake_minimum_required(VERSION 3.20)
project(sots_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)  # lenkes inn i GDExtension (delt bibliotek)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(sots_core STATIC
  src/noise.cpp
  src/hydrology.cpp
  src/world.cpp
  src/world_resources.cpp
  src/render.cpp
  src/valley.cpp
  src/towns.cpp
  src/settlement_roads.cpp
  src/settlement_market.cpp
  src/settlement_steward.cpp
  src/settlement_orders.cpp
  src/settlement_cargo.cpp
  src/settlement_freight.cpp
  src/settlement_roadout.cpp
  src/settlement_drover.cpp
  src/settlement_kin.cpp
  src/settlement_soil.cpp
  src/settlement_bonds.cpp
  src/settlement_cases.cpp
  src/hazards.cpp
  src/objects.cpp
  src/pathfinding.cpp
  src/people.cpp
  src/settlement.cpp
  src/buildings.cpp
  src/settlement_jobs.cpp
  src/settlement_needs.cpp
  src/settlement_farm.cpp
  src/settlement_family.cpp
  src/settlement_save.cpp
  src/settlement_build.cpp
  src/settlement_quarry.cpp
  src/settlement_mill.cpp
  src/settlement_daughter.cpp
  src/settlement_trade.cpp
  src/settlement_home.cpp
  src/settlement_goals.cpp
  src/settlement_fire.cpp
  src/settlement_fishrack.cpp
  src/settlement_charcoal.cpp
  src/settlement_book.cpp
  src/settlement_sickness.cpp
  src/settlement_predators.cpp
  src/settlement_skills.cpp
  src/settlement_odel.cpp
  src/settlement_refit.cpp
  src/settlement_holiday.cpp
  src/settlement_float.cpp
  src/settlement_ice.cpp
  src/looks.cpp
  src/settlement_forest.cpp
  src/settlement_ending.cpp
  src/settlement_politics.cpp
  src/settlement_barn.cpp
  src/settlement_weather.cpp
  src/settlement_decay.cpp
  src/settlement_migrate.cpp
  src/settlement_hazards.cpp
  src/settlement_year.cpp
  src/settlement_explore.cpp
  src/settlement_burial.cpp
)
target_include_directories(sots_core PUBLIC include)
if(MSVC)
  target_compile_options(sots_core PRIVATE /W4 /utf-8)
else()
  target_compile_options(sots_core PRIVATE -Wall -Wextra)
endif()

# Kommandolinjeverktøy: genererer et kart og skriver bilder (PPM) til disk
add_executable(sots_mapgen tools/mapgen_cli.cpp)
target_link_libraries(sots_mapgen PRIVATE sots_core)

# Tester
enable_testing()
add_executable(sots_tests tests/test_core.cpp)
target_link_libraries(sots_tests PRIVATE sots_core)
add_test(NAME sots_tests COMMAND sots_tests)

add_executable(sots_sim_tests tests/test_sim.cpp)
target_link_libraries(sots_sim_tests PRIVATE sots_core)
add_test(NAME sots_sim_tests COMMAND sots_sim_tests)
