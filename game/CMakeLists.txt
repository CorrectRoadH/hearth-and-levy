add_subdirectory(landscape)

add_library(tactics STATIC src/battle.cpp)
target_include_directories(tactics PUBLIC src)
target_link_libraries(tactics PUBLIC iso_options)

add_library(strategy STATIC
  src/rts/rules.cpp src/rts/navigation.cpp src/rts/world.cpp src/rts/orders.cpp
  src/rts/economy.cpp src/rts/movement.cpp src/rts/combat.cpp src/rts/director.cpp src/rts/digest.cpp)
target_link_libraries(strategy PUBLIC tactics)

add_library(multiplayer STATIC src/rts/transport.cpp src/rts/session.cpp src/rts/wire.cpp src/rts/save.cpp)
target_link_libraries(multiplayer PUBLIC strategy ws2_32 iphlpapi)

add_library(battle_art STATIC src/army.cpp src/field.cpp src/hud.cpp src/rts/woodland.cpp)
target_link_libraries(battle_art PUBLIC strategy iso realm gdi32 user32)
add_executable(battle src/main.cpp)
target_link_libraries(battle PRIVATE battle_art multiplayer)

if(BUILD_TESTING)
  add_executable(test_battle tests/test_battle.cpp)
  target_link_libraries(test_battle PRIVATE tactics)
  add_test(NAME tactics COMMAND test_battle)

  add_executable(test_poses tests/test_poses.cpp)
  target_link_libraries(test_poses PRIVATE battle_art)
  add_test(NAME poses COMMAND test_poses)

  add_executable(test_strategy tests/test_strategy.cpp)
  target_link_libraries(test_strategy PRIVATE strategy)
  add_test(NAME strategy COMMAND test_strategy)

  add_executable(test_network tests/test_network.cpp)
  target_link_libraries(test_network PRIVATE multiplayer)
  add_test(NAME network COMMAND test_network)
  set_tests_properties(network PROPERTIES TIMEOUT 45)
endif()
