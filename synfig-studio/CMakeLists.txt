cmake_minimum_required(VERSION 3.5)
include(SynfigIntltool)

project(synfigstudio)

# using latest stable standard, but not strictly
# the rest is done via target_compile_features instead
set(CMAKE_CXX_STANDARD 11)

add_subdirectory(src)

add_subdirectory(brushes)
add_subdirectory(images)
add_subdirectory(plugins)
add_subdirectory(po)
add_subdirectory(sounds)

if (${ENABLE_TESTS})
    enable_testing()
    add_subdirectory(test)
endif()

# Full GPL text for the About dialog
configure_file(${CMAKE_SOURCE_DIR}/LICENSE ${SYNFIG_BUILD_ROOT}/share/synfig/LICENSE COPYONLY)
install(FILES ${CMAKE_SOURCE_DIR}/LICENSE DESTINATION share/synfig)

# Text of Help > What's New
foreach(CHANGELOG CHANGELOG.en.md CHANGELOG.pt_BR.md)
    configure_file(${CMAKE_SOURCE_DIR}/docs/changelog/${CHANGELOG} ${SYNFIG_BUILD_ROOT}/share/synfig/changelog/${CHANGELOG} COPYONLY)
    install(FILES ${CMAKE_SOURCE_DIR}/docs/changelog/${CHANGELOG} DESTINATION share/synfig/changelog)
endforeach()

file(MAKE_DIRECTORY "${SYNFIG_BUILD_ROOT}/share/appdata")
file(MAKE_DIRECTORY "${SYNFIG_BUILD_ROOT}/share/applications")

STUDIO_INTLTOOL_MERGE(
    TARGET_NAME appdata_xml
    INPUT_FILE ${CMAKE_CURRENT_SOURCE_DIR}/org.synfig.SynfigStudio.appdata.xml.in
    OUTPUT_FILE "io.github.pattchvs.Lullaby.appdata.xml"
    INSTALL_DESTINATION "share/appdata"
)

if(NOT WIN32) # desktop file needs to be build only for nix systems
STUDIO_INTLTOOL_MERGE(
    DESKTOP
    TARGET_NAME desktop_file
    INPUT_FILE ${CMAKE_CURRENT_SOURCE_DIR}/org.synfig.SynfigStudio.desktop.in
    OUTPUT_FILE "io.github.pattchvs.Lullaby.desktop"
    INSTALL_DESTINATION "share/applications"
)
endif()

if(TARGET desktop_file)
    add_custom_command(
        TARGET desktop_file POST_BUILD
        COMMAND sed -i -E \"s|^Icon=\(.*\)|Icon=/usr/share/icons/hicolor/scalable/apps/io.github.pattchvs.Lullaby.svg|g\"
            ${SYNFIG_BUILD_ROOT}/share/applications/io.github.pattchvs.Lullaby.desktop
    )
endif()

add_dependencies(synfigstudio
    build_images
    build_pofiles_synfigstudio
)

if(NOT MSVC)
if(TARGET plugins_xml)
    add_dependencies(synfigstudio plugins_xml)
endif()

if(TARGET appdata_xml)
    add_dependencies(synfigstudio appdata_xml)
endif()

if(TARGET desktop_file)
    add_dependencies(synfigstudio desktop_file)
endif()
endif()
