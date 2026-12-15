add_executable(test_app_layerduplicate app_layerduplicate.cpp)
target_link_libraries(test_app_layerduplicate PRIVATE synfigapp)
target_include_directories(test_app_layerduplicate PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_layerduplicate COMMAND test_app_layerduplicate)

add_executable(test_app_createik app_createik.cpp)
target_link_libraries(test_app_createik PRIVATE synfigapp libsynfig)
target_include_directories(test_app_createik PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_createik mod_lullaby_ik)
add_test(NAME test_app_createik COMMAND test_app_createik)

add_executable(test_smach smach.cpp)
target_link_libraries(test_smach PRIVATE synfigapp libsynfig)
target_include_directories(test_smach PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_smach COMMAND test_smach)

add_executable(test_app_settings_import settings_import.cpp)
target_link_libraries(test_app_settings_import PRIVATE synfigapp libsynfig)
target_include_directories(test_app_settings_import PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_settings_import COMMAND test_app_settings_import)

add_executable(test_app_xsheet app_xsheet.cpp)
target_link_libraries(test_app_xsheet PRIVATE synfigapp libsynfig)
target_include_directories(test_app_xsheet PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_xsheet COMMAND test_app_xsheet)

add_executable(test_app_python app_python.cpp)
target_link_libraries(test_app_python PRIVATE synfigapp libsynfig)
target_include_directories(test_app_python PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_python COMMAND test_app_python)

add_executable(test_app_onion_shift_trace app_onion_shift_trace.cpp)
target_link_libraries(test_app_onion_shift_trace PRIVATE synfigapp libsynfig)
target_include_directories(test_app_onion_shift_trace PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_onion_shift_trace COMMAND test_app_onion_shift_trace)

add_executable(test_app_valuegraph app_valuegraph.cpp)
target_link_libraries(test_app_valuegraph PRIVATE synfigapp libsynfig)
target_include_directories(test_app_valuegraph PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_valuegraph COMMAND test_app_valuegraph)

add_executable(test_app_nodeview app_nodeview.cpp)
target_link_libraries(test_app_nodeview PRIVATE synfigapp libsynfig)
target_include_directories(test_app_nodeview PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_nodeview mod_lullaby_nodes mod_geometry lyr_std)
add_test(NAME test_app_nodeview COMMAND test_app_nodeview)

add_executable(test_app_nodeview_t84 app_nodeview_t84.cpp)
target_link_libraries(test_app_nodeview_t84 PRIVATE synfigapp libsynfig)
target_include_directories(test_app_nodeview_t84 PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_nodeview_t84 mod_lullaby_nodes mod_lullaby_raster mod_geometry lyr_std)
add_test(NAME test_app_nodeview_t84 COMMAND test_app_nodeview_t84)

add_executable(test_app_vectorcut app_vectorcut.cpp)
target_link_libraries(test_app_vectorcut PRIVATE synfigapp libsynfig)
target_include_directories(test_app_vectorcut PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_vectorcut mod_lullaby_nodes mod_lullaby_textured_outline mod_geometry lyr_std)
add_test(NAME test_app_vectorcut COMMAND test_app_vectorcut)

add_executable(test_app_pivots app_pivots.cpp)
target_link_libraries(test_app_pivots PRIVATE synfigapp libsynfig)
target_include_directories(test_app_pivots PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_pivots mod_lullaby_nodes mod_geometry lyr_std)
add_test(NAME test_app_pivots COMMAND test_app_pivots)

add_executable(test_app_stack_to_nodes app_stack_to_nodes.cpp)
target_link_libraries(test_app_stack_to_nodes PRIVATE synfigapp libsynfig)
target_include_directories(test_app_stack_to_nodes PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(test_app_stack_to_nodes PRIVATE LULLABY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_dependencies(test_app_stack_to_nodes mod_lullaby_nodes mod_geometry lyr_std mod_png)
add_test(NAME test_app_stack_to_nodes COMMAND test_app_stack_to_nodes)

add_executable(test_app_brush app_brush.cpp)
target_link_libraries(test_app_brush PRIVATE synfigapp libsynfig)
target_include_directories(test_app_brush PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_brush COMMAND test_app_brush)

add_executable(test_app_frames app_frames.cpp)
target_link_libraries(test_app_frames PRIVATE synfigapp libsynfig)
target_include_directories(test_app_frames PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_frames COMMAND test_app_frames)

add_executable(test_app_layerkeys app_layerkeys.cpp)
target_link_libraries(test_app_layerkeys PRIVATE synfigapp libsynfig)
target_include_directories(test_app_layerkeys PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_layerkeys COMMAND test_app_layerkeys)
add_executable(test_app_animatemode app_animatemode.cpp)
target_link_libraries(test_app_animatemode PRIVATE synfigapp libsynfig)
target_include_directories(test_app_animatemode PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_animatemode COMMAND test_app_animatemode)

add_executable(test_app_retime app_retime.cpp)
target_link_libraries(test_app_retime PRIVATE synfigapp libsynfig)
target_include_directories(test_app_retime PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_retime mod_lullaby_nodes mod_geometry lyr_std)
add_test(NAME test_app_retime COMMAND test_app_retime)

add_executable(test_app_functions app_functions.cpp)
target_link_libraries(test_app_functions PRIVATE synfigapp libsynfig)
target_include_directories(test_app_functions PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_functions COMMAND test_app_functions)

add_executable(test_app_motionpath app_motionpath.cpp)
target_link_libraries(test_app_motionpath PRIVATE synfigapp libsynfig)
target_include_directories(test_app_motionpath PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_motionpath COMMAND test_app_motionpath)

add_executable(test_app_ease app_ease.cpp)
target_link_libraries(test_app_ease PRIVATE synfigapp libsynfig)
target_include_directories(test_app_ease PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_ease COMMAND test_app_ease)

add_executable(test_app_raster_anim app_raster_anim.cpp)
target_link_libraries(test_app_raster_anim PRIVATE synfigapp libsynfig)
target_include_directories(test_app_raster_anim PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_raster_anim mod_lullaby_raster mod_png)
add_test(NAME test_app_raster_anim COMMAND test_app_raster_anim)

add_executable(test_app_whatsnew app_whatsnew.cpp)
target_link_libraries(test_app_whatsnew PRIVATE synfigapp libsynfig)
target_include_directories(test_app_whatsnew PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(test_app_whatsnew PRIVATE CHANGELOG_DIR="${CMAKE_SOURCE_DIR}/docs/changelog")
add_test(NAME test_app_whatsnew COMMAND test_app_whatsnew)

add_executable(test_app_breakdown app_breakdown.cpp)
target_link_libraries(test_app_breakdown PRIVATE synfigapp libsynfig)
target_include_directories(test_app_breakdown PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME test_app_breakdown COMMAND test_app_breakdown)

add_executable(test_app_pastespecial app_pastespecial.cpp)
target_link_libraries(test_app_pastespecial PRIVATE synfigapp libsynfig)
target_include_directories(test_app_pastespecial PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_dependencies(test_app_pastespecial mod_lullaby_nodes)
add_test(NAME test_app_pastespecial COMMAND test_app_pastespecial)

if (NOT WIN32)
set_target_properties(
        test_app_layerduplicate test_app_createik test_app_settings_import test_app_xsheet test_app_python test_app_onion_shift_trace test_app_valuegraph test_app_nodeview test_app_nodeview_t84 test_app_vectorcut test_app_pivots test_app_stack_to_nodes test_app_raster_anim test_app_brush test_app_frames test_app_layerkeys test_app_animatemode test_app_retime test_app_functions test_app_motionpath test_app_ease test_app_whatsnew test_app_breakdown test_app_pastespecial test_smach
        PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/test
)
endif()
