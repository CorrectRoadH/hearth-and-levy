add_subdirectory(landscape)

add_library(terrain STATIC src/terrain.cpp)
target_include_directories(terrain PUBLIC src)
target_link_libraries(terrain PUBLIC iso_options PRIVATE land_noise)

if(WIN32)
  set(PLATFORM win32)
  set(PLATFORM_LIBRARIES user32 gdi32 shell32 ole32 advapi32)
  set(NETWORK_LIBRARIES ws2_32 iphlpapi)
else()
  find_package(X11 REQUIRED COMPONENTS Xi Xrandr)
  set(PLATFORM posix)
  set(PLATFORM_LIBRARIES X11::X11 X11::Xi X11::Xrandr)
  set(NETWORK_LIBRARIES)
endif()
# Everything that differs between operating systems.
add_library(platform STATIC src/platform/unpack.cpp src/platform/log.cpp src/platform/system_${PLATFORM}.cpp
  src/platform/endpoint_${PLATFORM}.cpp src/platform/window_$<IF:$<PLATFORM_ID:Windows>,win32,x11>.cpp)
target_include_directories(platform PUBLIC src)
target_link_libraries(platform PUBLIC iso_options iso PRIVATE ${PLATFORM_LIBRARIES})

# What a player chose for this computer.
add_library(preferences STATIC src/play/preferences.cpp)
target_link_libraries(preferences PUBLIC platform)

add_subdirectory(src/people)

add_library(tactics STATIC src/battle.cpp)
target_include_directories(tactics PUBLIC src)
target_link_libraries(tactics PUBLIC motion terrain)

add_library(strategy STATIC
  src/town/siege.cpp src/town/fishery.cpp src/town/borders.cpp src/town/justice.cpp src/town/armoury.cpp src/town/bandits.cpp src/town/hero.cpp src/town/hero_band.cpp src/town/personal.cpp src/town/field.cpp src/town/improvise.cpp src/town/interruption.cpp src/town/perimeter.cpp src/town/scouts.cpp src/town/study.cpp
  src/town/layout.cpp src/town/community.cpp src/town/ambitions.cpp src/town/grievances.cpp src/town/conflict.cpp src/town/expedition.cpp src/town/storm.cpp src/town/terms.cpp src/town/errands.cpp src/town/leadership.cpp src/town/frontier.cpp src/town/muster.cpp src/town/life.cpp src/town/ledger.cpp src/town/contracts.cpp src/town/work.cpp
  src/town/market.cpp src/town/provisions.cpp src/town/trade.cpp src/town/trader.cpp src/town/offers.cpp src/town/flock.cpp src/town/farming.cpp src/town/housing.cpp src/town/visits.cpp src/town/tailoring.cpp
  src/rts/direct.cpp src/town/control.cpp src/town/duel.cpp src/town/districts.cpp src/town/streets.cpp
  src/town/orders.cpp src/town/counters.cpp src/town/schedule.cpp src/town/watch.cpp src/town/walls.cpp src/town/defences.cpp
  src/rts/rules.cpp src/rts/hydrology.cpp src/rts/navigation.cpp src/rts/world.cpp src/rts/orders.cpp
  src/rts/economy.cpp src/rts/movement.cpp src/rts/combat.cpp src/rts/ballistics.cpp src/rts/archery.cpp src/rts/director.cpp src/rts/digest.cpp)
target_link_libraries(strategy PUBLIC tactics)

add_library(multiplayer STATIC src/town/view.cpp src/town/ledger_wire.cpp src/rts/transport.cpp src/rts/session.cpp src/rts/clock_vote.cpp src/rts/wire.cpp src/rts/save.cpp src/rts/town_save.cpp)
target_link_libraries(multiplayer PUBLIC strategy PRIVATE ${NETWORK_LIBRARIES})
target_compile_definitions(multiplayer PRIVATE GAME_VERSION="${PROJECT_VERSION}")

# Text, icons and shapes, drawn the same way on every system.
add_library(ui STATIC src/ui/outline.cpp src/ui/typeface.cpp src/ui/phrases.cpp src/ui/i18n.cpp src/ui/canvas.cpp)
target_link_libraries(ui PUBLIC motion terrain platform iso)


add_library(battle_art STATIC src/army.cpp src/field.cpp src/hud.cpp src/rts/woodland.cpp src/rts/gardens.cpp
  src/rts/actors.cpp src/rts/loadouts.cpp src/play/architecture.cpp src/play/daylight.cpp)
target_link_libraries(battle_art PUBLIC people strategy iso realm ui)
add_executable(battle src/main.cpp
  src/play/field_orders.cpp src/play/diplomacy.cpp src/play/docks.cpp src/play/navigation.cpp src/play/selection.cpp src/play/game_actions.cpp
  src/play/town_app.cpp src/play/display.cpp src/play/preference_page.cpp src/play/overlays.cpp src/play/guide_page.cpp src/play/research_page.cpp src/play/bulletins.cpp src/play/loading.cpp src/play/saved_towns.cpp src/play/first_person.cpp src/play/handoff.cpp src/play/eye_hud.cpp src/play/hero_ui.cpp src/play/council.cpp src/play/controls.cpp src/play/map.cpp src/play/lobby.cpp
  src/play/households.cpp src/play/residents.cpp src/play/errands.cpp src/play/leadership.cpp src/play/watch.cpp src/play/war.cpp src/play/families.cpp src/play/trader.cpp src/play/commerce.cpp src/play/inventory.cpp
  src/play/outfitter.cpp src/play/skills.cpp src/play/fields.cpp src/play/smoke.cpp
  src/inspection/app.cpp src/inspection/review.cpp src/inspection/player.cpp src/inspection/fitting.cpp src/inspection/lineup.cpp)
set(GAME_ART company.pack equipment.pack atelier.pack settlement.pack grips.pack inventory.rgba crest.rgba)
list(TRANSFORM GAME_ART PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/art/runtime/")
file(GLOB GAME_FONTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/art/fonts/*")
file(GLOB GAME_LANGUAGES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/art/lang/*.lang")
add_custom_target(battle_assets
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:battle>/art/fonts" "$<TARGET_FILE_DIR:battle>/art/lang"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GAME_ART} "$<TARGET_FILE_DIR:battle>/art/"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GAME_FONTS} "$<TARGET_FILE_DIR:battle>/art/fonts/"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GAME_LANGUAGES} "$<TARGET_FILE_DIR:battle>/art/lang/"
  VERBATIM)
add_dependencies(battle battle_assets)
set_target_properties(battle PROPERTIES OUTPUT_NAME "HearthAndLevy")
if(WIN32)
  enable_language(RC)
  configure_file(src/ui/windows.rc.in "${CMAKE_CURRENT_BINARY_DIR}/windows.rc" @ONLY)
  target_sources(battle PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/windows.rc" src/ui/windows.manifest)
  # No terminal opens beside the game. One that starts it still shows its output.
  set_target_properties(battle PROPERTIES WIN32_EXECUTABLE ON)
  target_link_options(battle PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/ENTRY:mainCRTStartup>)
endif()
target_link_libraries(battle PRIVATE battle_art multiplayer preferences)
target_compile_definitions(battle PRIVATE GAME_VERSION="${PROJECT_VERSION}")

if(BUILD_TESTING)
  add_executable(test_steady tests/test_steady.cpp)
  target_link_libraries(test_steady PRIVATE motion)
  add_test(NAME steady COMMAND test_steady)
  add_executable(test_i18n tests/test_i18n.cpp)
  target_link_libraries(test_i18n PRIVATE ui)
  add_dependencies(test_i18n battle_assets)
  add_test(NAME i18n COMMAND test_i18n "${CMAKE_CURRENT_SOURCE_DIR}/art")
  add_executable(test_preferences tests/test_preferences.cpp)
  target_link_libraries(test_preferences PRIVATE preferences)
  add_test(NAME preferences COMMAND test_preferences)
  add_executable(test_saved_towns tests/test_saved_towns.cpp src/play/saved_towns.cpp)
  target_link_libraries(test_saved_towns PRIVATE multiplayer)
  add_test(NAME saved_towns COMMAND test_saved_towns)
  add_executable(test_handoff tests/test_handoff.cpp src/play/handoff.cpp)
  target_link_libraries(test_handoff PRIVATE battle_art multiplayer)
  add_test(NAME handoff COMMAND test_handoff)
  foreach(case IN ITEMS hero clock_vote wild_orders scouts interruption personal bandits levy_battle siege survey estuary_network hunger_network food_war hand_arms field_orders fish_meals borders fishery)
    add_executable(test_${case} tests/test_${case}.cpp)
    target_link_libraries(test_${case} PRIVATE multiplayer)
    add_test(NAME ${case} COMMAND test_${case})
  endforeach()
  add_test(NAME levy_raid COMMAND test_levy_battle --raid)
  add_executable(test_counter_network tests/test_counter_network.cpp)
  target_link_libraries(test_counter_network PRIVATE multiplayer)
  add_test(NAME counter_network COMMAND test_counter_network)
  add_executable(test_window tests/test_window.cpp)
  target_link_libraries(test_window PRIVATE battle_art)
  add_test(NAME terrain_window COMMAND test_window)
  add_executable(test_visibility tests/test_visibility.cpp)
  target_link_libraries(test_visibility PRIVATE multiplayer)
  add_test(NAME visibility COMMAND test_visibility)

  add_executable(test_flock tests/test_flock.cpp)
  target_link_libraries(test_flock PRIVATE multiplayer)
  add_test(NAME flock COMMAND test_flock)
  add_executable(test_interaction tests/test_interaction.cpp src/play/first_person.cpp)
  target_link_libraries(test_interaction PRIVATE battle_art multiplayer)
  add_test(NAME interaction COMMAND test_interaction)
  foreach(topic IN ITEMS ambitions raiders)
    add_executable(test_${topic} tests/test_${topic}.cpp)
    target_link_libraries(test_${topic} PRIVATE multiplayer)
    add_test(NAME ${topic} COMMAND test_${topic})
  endforeach()
  add_executable(test_landscape tests/test_landscape.cpp)
  target_link_libraries(test_landscape PRIVATE multiplayer)
  add_test(NAME landscape COMMAND test_landscape)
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
  add_executable(test_stride tests/test_stride.cpp)
  target_link_libraries(test_stride PRIVATE motion)
  add_test(NAME stride COMMAND test_stride)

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

  add_executable(test_frontier_sweep tests/test_frontier_sweep.cpp)
  target_link_libraries(test_frontier_sweep PRIVATE multiplayer)
  add_test(NAME frontier_sweep COMMAND test_frontier_sweep)
  add_executable(test_field_armies tests/test_field_armies.cpp tests/field_views.cpp)
  target_link_libraries(test_field_armies PRIVATE multiplayer battle_art)
  add_test(NAME field_armies COMMAND test_field_armies)
  add_executable(test_frontier tests/test_frontier.cpp)
  target_link_libraries(test_frontier PRIVATE multiplayer)
  add_test(NAME frontier COMMAND test_frontier)
  add_executable(test_recovery tests/test_recovery.cpp)
  target_link_libraries(test_recovery PRIVATE multiplayer)
  add_test(NAME recovery COMMAND test_recovery)
  add_executable(test_war_network tests/test_war_network.cpp)
  target_link_libraries(test_war_network PRIVATE multiplayer)
  add_test(NAME war_network COMMAND test_war_network)
  add_test(NAME treaty_network COMMAND test_war_network --settle)
  add_executable(test_conflict_lifecycle tests/test_conflict_lifecycle.cpp)
  target_link_libraries(test_conflict_lifecycle PRIVATE multiplayer)
  add_test(NAME conflict_lifecycle COMMAND test_conflict_lifecycle)
  foreach(civic IN ITEMS rivals research leadership errands civic_network civic_policies trade_reward survival muster)
    add_executable(test_${civic} tests/test_${civic}.cpp)
    target_link_libraries(test_${civic} PRIVATE multiplayer)
    add_test(NAME ${civic} COMMAND test_${civic})
  endforeach()
  add_executable(test_battle_tactics tests/test_battle_tactics.cpp)
  target_link_libraries(test_battle_tactics PRIVATE multiplayer)
  add_test(NAME battle_tactics COMMAND test_battle_tactics)
  add_executable(test_campaign tests/test_campaign.cpp)
  target_link_libraries(test_campaign PRIVATE multiplayer)
  add_test(NAME campaign COMMAND test_campaign)
  add_executable(test_grievances tests/test_grievances.cpp)
  target_link_libraries(test_grievances PRIVATE multiplayer)
  add_test(NAME grievances COMMAND test_grievances)
  add_executable(test_crowd_overview tests/test_crowd_overview.cpp)
  target_link_libraries(test_crowd_overview PRIVATE battle_art)
  add_dependencies(test_crowd_overview battle_assets)
  add_test(NAME crowd_overview COMMAND test_crowd_overview "$<TARGET_FILE_DIR:test_crowd_overview>/art")
  add_executable(test_clash tests/test_clash.cpp)
  target_link_libraries(test_clash PRIVATE multiplayer)
  add_test(NAME clash COMMAND test_clash)
  add_executable(test_battle_scale tests/test_battle_scale.cpp)
  target_link_libraries(test_battle_scale PRIVATE multiplayer)
  add_test(NAME battle_scale COMMAND test_battle_scale)
  add_test(NAME battle_loopback COMMAND test_battle_scale --loopback)
  add_executable(test_raid tests/test_raid.cpp)
  target_link_libraries(test_raid PRIVATE multiplayer)
  add_test(NAME raid COMMAND test_raid)
  add_test(NAME direct_raid COMMAND test_raid --direct)
  set_tests_properties(raid direct_raid PROPERTIES TIMEOUT 90)

  add_executable(test_town_save tests/test_town_save.cpp)
  target_link_libraries(test_town_save PRIVATE multiplayer)
  add_test(NAME town_save COMMAND test_town_save)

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
