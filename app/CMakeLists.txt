# SPDX-License-Identifier: GPL-3.0-or-later
qt_add_executable(daylayer
    main.cpp
    benchmark.cpp
    benchmark.h
    bench_stats.h
    instance_server.cpp
    instance_server.h
    palette.cpp
    palette.h
)

# Design tokens live in ui/tokens and are exposed as the Tokens singleton of this module.
set(tokens_qml ${PROJECT_SOURCE_DIR}/ui/tokens/Tokens.qml)
set_source_files_properties(${tokens_qml} PROPERTIES QT_QML_SINGLETON_TYPE TRUE QT_RESOURCE_ALIAS Tokens.qml)

qt_add_qml_module(daylayer
    URI Daylayer
    QML_FILES qml/Palette.qml ${tokens_qml}
    SOURCES palette_model.cpp palette_model.h
)

target_link_libraries(daylayer PRIVATE
    daylayer_core
    daylayer_warnings
    Qt6::Gui
    Qt6::Network
    Qt6::Quick
)

target_compile_definitions(daylayer PRIVATE
    DAYLAYER_VERSION="${PROJECT_VERSION}"
    DAYLAYER_APP_ID="${DAYLAYER_APP_ID}"
)

if(LINUX)
    target_sources(daylayer PRIVATE
        ${PROJECT_SOURCE_DIR}/platform/linux/global_shortcuts.cpp
        ${PROJECT_SOURCE_DIR}/platform/linux/global_shortcuts.h
    )
    target_link_libraries(daylayer PRIVATE Qt6::DBus)

    # GNOME's portals only accept an app ID with an installed .desktop file.
    configure_file(${PROJECT_SOURCE_DIR}/data/io.daylayer.Daylayer.desktop.in
                   ${DAYLAYER_APP_ID}.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${DAYLAYER_APP_ID}.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
endif()
# The import scan links static QML plugins; distro Qt is shared, so there is nothing to link.
set_target_properties(daylayer PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)

install(TARGETS daylayer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
