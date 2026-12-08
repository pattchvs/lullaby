add_library(mod_lullaby_particles MODULE
    "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_particles.cpp"
)

target_link_libraries(mod_lullaby_particles libsynfig)

install(
    TARGETS mod_lullaby_particles
    DESTINATION lib/synfig/modules
)
