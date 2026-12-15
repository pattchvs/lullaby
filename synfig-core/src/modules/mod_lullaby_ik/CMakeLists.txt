add_library(mod_lullaby_ik MODULE
        "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/valuenode_lullaby_ik2.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/valuenode_lullaby_ik_fabrik.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/valuenode_lullaby_ik_nail.cpp"
)

target_link_libraries(mod_lullaby_ik PRIVATE libsynfig)

install (
    TARGETS mod_lullaby_ik
    DESTINATION lib/synfig/modules
)
