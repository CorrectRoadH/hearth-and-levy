add_library(motion STATIC locomotion.cpp stride.cpp)
target_include_directories(motion PUBLIC ..)
target_link_libraries(motion PUBLIC iso_options)

add_library(people STATIC ../assets.cpp armour.cpp model.cpp clothing.cpp weapons.cpp character.cpp
  animation.cpp view_arms.cpp skin.cpp combat_pose.cpp improvised.cpp fall.cpp work.cpp rowing.cpp)
target_include_directories(people PUBLIC ..)
target_link_libraries(people PUBLIC motion terrain iso)
if(WIN32)
  target_link_libraries(people PRIVATE cabinet)
endif()
