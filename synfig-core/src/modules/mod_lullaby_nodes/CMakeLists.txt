add_library(mod_lullaby_nodes MODULE
        "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_camera.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_glow.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_node_graph.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/layer_lullaby_node_params.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/lullaby_effect_tasks.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/curve_deformation.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/master_controller.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/valuenode_lullaby_drawing_pivot.cpp"
)

target_link_libraries(mod_lullaby_nodes PRIVATE libsynfig)

install (
    TARGETS mod_lullaby_nodes
    DESTINATION lib/synfig/modules
)
