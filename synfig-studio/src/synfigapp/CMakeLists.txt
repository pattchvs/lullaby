add_library(synfigapp SHARED "")

target_include_directories(synfigapp SYSTEM PUBLIC ${LIBXML_INCLUDE_DIRS})

target_sources(synfigapp
    PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/action.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/action_param.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/action_system.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/blineconvert.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/wplistconverter.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/canvasinterface.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/inputdevice.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/instance.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/onion_shift_trace.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/python_engine.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/settings.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/timegather.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/uimanager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/value_desc.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/artlayers.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/paintbucket.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/pivots.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/vectorcut.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/nodeviewmodel.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/valuegraphmodel.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/rigparts.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/contourink.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/xsheetmodel.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/frames.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/layerkeys.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/retime.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/functions.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/motionpath.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/motionspline.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/waypointease.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/lipsyncmouths.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/breakdown.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/exportpresets.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/pastespecial.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/previewcache.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/brushmanager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/lineshapes.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/palettemanager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/viewcontrols.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/drawingguides.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/morphing.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/cameramanager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/particlesystem.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/soundmanager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/librarymanager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/importvectorizer.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/workspaceprefs.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/whatsnew.cpp"
)
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/whatsnew.cpp" PROPERTIES COMPILE_DEFINITIONS "LULLABY_VERSION=\"${LULLABY_VERSION}\"")

target_link_libraries(synfigapp PUBLIC libsynfig Python3::Python PkgConfig::MYPAINT)
if(MINGW)
    # PyMODINIT_FUNC adds __declspec(dllexport) to PyInit_lullaby, which disables
    # MinGW's implicit export-all behavior unless requested explicitly.
    target_link_options(synfigapp PRIVATE "-Wl,--export-all-symbols")
endif()

include(actions/CMakeLists.txt)
include(vectorizer/CMakeLists.txt)

if(WIN32)
    install(
        TARGETS synfigapp
        DESTINATION bin
    )
else()
    install(
        TARGETS synfigapp
        DESTINATION lib
    )
endif()
