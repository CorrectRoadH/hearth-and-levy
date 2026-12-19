add_subdirectory(landscape)

add_subdirectory(src/people)

add_library(tactics STATIC src/battle.cpp)
target_include_directories(tactics PUBLIC src)
target_link_libraries(tactics PUBLIC motion)

add_library(strategy STATIC
  src/town/community.cpp src/town/life.cpp src/town/ledger.cpp src/town/contracts.cpp src/town/work.cpp
  src/town/market.cpp src/town/provisions.cpp src/town/trade.cpp src/town/trader.cpp src/town/offers.cpp src/town/flock.cpp src/town/farming.cpp src/town/housing.cpp src/town/visits.cpp src/town/tailoring.cpp
  src/rts/direct.cpp src/town/control.cpp src/town/duel.cpp
  src/town/orders.cpp src/town/schedule.cpp src/town/watch.cpp src/town/walls.cpp
  src/rts/rules.cpp src/rts/navigation.cpp src/rts/world.cpp src/rts/orders.cpp
  src/rts/economy.cpp src/rts/movement.cpp src/rts/combat.cpp src/rts/ballistics.cpp src/rts/archery.cpp src/rts/director.cpp src/rts/digest.cpp)
target_link_libraries(strategy PUBLIC tactics)

add_library(multiplayer STATIC src/town/view.cpp src/town/ledger_wire.cpp src/rts/transport.cpp src/rts/session.cpp src/rts/wire.cpp src/rts/save.cpp)
target_link_libraries(multiplayer PUBLIC strategy ws2_32 iphlpapi)


add_library(battle_art STATIC src/army.cpp src/field.cpp src/hud.cpp src/rts/woodland.cpp src/rts/gardens.cpp
  src/rts/actors.cpp src/rts/loadouts.cpp src/play/architecture.cpp src/play/daylight.cpp)
target_link_libraries(battle_art PUBLIC people strategy iso realm gdi32 user32)
add_executable(battle src/main.cpp
  src/play/town_app.cpp src/play/first_person.cpp src/play/eye_hud.cpp src/play/council.cpp src/play/controls.cpp src/play/map.cpp src/play/lobby.cpp
  src/play/households.cpp src/play/watch.cpp src/play/families.cpp src/play/trader.cpp src/play/commerce.cpp src/play/inventory.cpp
  src/play/outfitter.cpp src/play/skills.cpp src/play/fields.cpp src/play/smoke.cpp
  src/inspection/app.cpp src/inspection/review.cpp src/inspection/player.cpp src/inspection/fitting.cpp src/inspection/lineup.cpp src/ui/canvas.cpp)
add_custom_target(battle_assets
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/art"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/art/company.pack" "${CMAKE_CURRENT_SOURCE_DIR}/art/equipment.pack" "${CMAKE_CURRENT_SOURCE_DIR}/art/atelier.pack" "${CMAKE_CURRENT_SOURCE_DIR}/art/settlement.pack" "${CMAKE_CURRENT_SOURCE_DIR}/art/grips.pack"
    "${CMAKE_CURRENT_SOURCE_DIR}/art/inventory.rgba" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/art/"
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

  add_executable(test_first_person tests/test_first_person.cpp)
  target_link_libraries(test_first_person PRIVATE battle_art)
  add_dependencies(test_first_person battle_assets)
  add_test(NAME first_person COMMAND test_first_person "$<TARGET_FILE_DIR:test_first_person>/art")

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

  add_executable(test_ownership tests/test_ownership.cpp)
  target_link_libraries(test_ownership PRIVATE multiplayer)
  add_test(NAME ownership COMMAND test_ownership)

  add_executable(test_tailoring tests/test_tailoring.cpp)
  target_link_libraries(test_tailoring PRIVATE multiplayer)
  add_test(NAME tailoring COMMAND test_tailoring)

  add_executable(test_households tests/test_households.cpp)
  target_link_libraries(test_households PRIVATE multiplayer)
  add_test(NAME households COMMAND test_households)

  add_executable(test_provisions tests/test_provisions.cpp)
  target_link_libraries(test_provisions PRIVATE multiplayer)
  add_test(NAME provisions COMMAND test_provisions)

  add_executable(test_market tests/test_market.cpp)
  target_link_libraries(test_market PRIVATE multiplayer)
  add_test(NAME market COMMAND test_market)

  add_executable(test_control tests/test_control.cpp)
  target_link_libraries(test_control PRIVATE multiplayer)
  add_test(NAME control COMMAND test_control)
  add_executable(test_trader tests/test_trader.cpp)
  target_link_libraries(test_trader PRIVATE multiplayer)
  add_test(NAME trader COMMAND test_trader)

  add_executable(test_walls tests/test_walls.cpp)
  target_link_libraries(test_walls PRIVATE multiplayer)
  add_test(NAME walls COMMAND test_walls)

  add_executable(test_watch tests/test_watch.cpp)
  target_link_libraries(test_watch PRIVATE multiplayer)
  add_test(NAME watch COMMAND test_watch)

  add_executable(test_encounter tests/test_encounter.cpp src/play/first_person.cpp)
  target_link_libraries(test_encounter PRIVATE battle_art multiplayer)
  foreach(scenario IN ITEMS melee bow shield death)
    add_test(NAME encounter_${scenario} COMMAND test_encounter ${scenario})
    set_tests_properties(encounter_${scenario} PROPERTIES TIMEOUT 90)
  endforeach()

  add_executable(test_raid tests/test_raid.cpp)
  target_link_libraries(test_raid PRIVATE multiplayer)
  add_test(NAME raid COMMAND test_raid)
  add_test(NAME direct_raid COMMAND test_raid --direct)
  set_tests_properties(raid direct_raid PROPERTIES TIMEOUT 90)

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
