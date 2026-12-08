add_library(mod_lullaby_deform MODULE
        "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_curve_deform.cpp"
)

target_link_libraries(mod_lullaby_deform PRIVATE libsynfig)

install (
    TARGETS mod_lullaby_deform
    DESTINATION lib/synfig/modules
)
