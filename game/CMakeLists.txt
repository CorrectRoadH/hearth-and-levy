add_subdirectory(landscape)

add_subdirectory(src/people)

add_library(tactics STATIC src/battle.cpp)
target_include_directories(tactics PUBLIC src)
target_link_libraries(tactics PUBLIC motion)

add_library(strategy STATIC
  src/town/community.cpp
  src/rts/rules.cpp src/rts/navigation.cpp src/rts/world.cpp src/rts/orders.cpp
  src/rts/economy.cpp src/rts/movement.cpp src/rts/combat.cpp src/rts/director.cpp src/rts/digest.cpp)
target_link_libraries(strategy PUBLIC tactics)

add_library(multiplayer STATIC src/town/view.cpp src/rts/transport.cpp src/rts/session.cpp src/rts/wire.cpp src/rts/save.cpp)
target_link_libraries(multiplayer PUBLIC strategy ws2_32 iphlpapi)


add_library(battle_art STATIC src/army.cpp src/field.cpp src/hud.cpp src/rts/woodland.cpp
  src/rts/actors.cpp src/rts/loadouts.cpp)
target_link_libraries(battle_art PUBLIC people strategy iso realm gdi32 user32)
add_executable(battle src/main.cpp src/inspection/app.cpp src/inspection/review.cpp src/inspection/player.cpp src/inspection/fitting.cpp src/inspection/lineup.cpp src/ui/canvas.cpp)
add_custom_target(battle_assets
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/art"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/art/company.pack" "${CMAKE_CURRENT_SOURCE_DIR}/art/equipment.pack" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/art/"
  VERBATIM)
add_dependencies(battle battle_assets)
target_link_libraries(battle PRIVATE battle_art multiplayer)

if(BUILD_TESTING)
  add_executable(test_battle tests/test_battle.cpp)
  target_link_libraries(test_battle PRIVATE tactics)
  add_test(NAME tactics COMMAND test_battle)

  add_executable(test_poses tests/test_poses.cpp)
  target_link_libraries(test_poses PRIVATE battle_art)
  add_test(NAME poses COMMAND test_poses)

  add_executable(test_people tests/test_people.cpp)
  target_link_libraries(test_people PRIVATE battle_art)
  add_dependencies(test_people battle_assets)
  add_test(NAME people COMMAND test_people "$<TARGET_FILE_DIR:test_people>/art")

  add_executable(test_catalogue tests/test_catalogue.cpp src/inspection/lineup.cpp)
  target_link_libraries(test_catalogue PRIVATE battle_art)
  add_test(NAME catalogue COMMAND test_catalogue)

  add_executable(test_motion_review tests/test_motion_review.cpp)
  target_link_libraries(test_motion_review PRIVATE battle_art)
  add_test(NAME motion_review COMMAND test_motion_review)

  add_executable(test_strategy tests/test_strategy.cpp)
  target_link_libraries(test_strategy PRIVATE strategy)
  add_test(NAME strategy COMMAND test_strategy)

  add_executable(test_community tests/test_community.cpp)
  target_link_libraries(test_community PRIVATE multiplayer)
  add_test(NAME community COMMAND test_community)

  add_executable(test_town_network tests/test_town_network.cpp)
  target_link_libraries(test_town_network PRIVATE multiplayer)
  add_test(NAME town_network COMMAND test_town_network)

  add_executable(test_network tests/test_network.cpp)
  target_link_libraries(test_network PRIVATE multiplayer)
  add_test(NAME network COMMAND test_network)
  set_tests_properties(network PROPERTIES TIMEOUT 45)
endif()

add_executable(export_harness EXCLUDE_FROM_ALL tools/export_harness.cpp)
target_link_libraries(export_harness PRIVATE battle_art)
