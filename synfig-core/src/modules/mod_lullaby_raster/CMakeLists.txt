add_library(mod_lullaby_raster MODULE
        "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_raster_anim.cpp"
)

target_link_libraries(mod_lullaby_raster PRIVATE libsynfig)

install (
    TARGETS mod_lullaby_raster
    DESTINATION lib/synfig/modules
)
