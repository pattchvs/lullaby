add_library(mod_lullaby_textured_outline MODULE
    "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_textured_outline.cpp"
)

target_link_libraries(mod_lullaby_textured_outline libsynfig)

install(
    TARGETS mod_lullaby_textured_outline
    DESTINATION lib/synfig/modules
)
