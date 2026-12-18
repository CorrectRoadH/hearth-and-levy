# The game. It uses the library through its public header only.
file(GLOB GAME_LAND CONFIGURE_DEPENDS land/*.cpp land/*.hpp)
add_library(land STATIC ${GAME_LAND})
target_include_directories(land PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(land PUBLIC iso_options iso)

# The world around the player, grown by TreeGen.
file(GLOB GAME_REALM CONFIGURE_DEPENDS realm/*.cpp realm/*.hpp base/*.hpp)
add_library(realm STATIC ${GAME_REALM})
target_link_libraries(realm PUBLIC land iso treegen)
