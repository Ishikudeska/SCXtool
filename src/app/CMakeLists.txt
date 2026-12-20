qt_add_executable(scapp WIN32
    main.cpp
)
if(WIN32)
    set(SC_APP_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/app.manifest")
    set(SC_APP_ICON "${PROJECT_SOURCE_DIR}/resources/icon/app.ico")
    configure_file(app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    add_library(scapp_resources OBJECT ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/app.rc
        PROPERTIES OBJECT_DEPENDS "${SC_APP_MANIFEST};${SC_APP_ICON}")
    set_target_properties(scapp_resources PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    target_sources(scapp PRIVATE $<TARGET_OBJECTS:scapp_resources>)
endif()

set_target_properties(scapp PROPERTIES OUTPUT_NAME ${APP_EXE_NAME})

# The controls style: every page's `import QtQuick.Controls` resolves to it,
# with Basic filling in for controls it doesn't restyle.
qt_add_library(scstyle STATIC)
set_source_files_properties(style/Chevron.qml PROPERTIES QT_QML_INTERNAL_TYPE TRUE)
qt_add_qml_module(scstyle
    URI ScStyle
    VERSION 1.0
    IMPORTS QtQuick.Controls.Basic
    QML_FILES
        style/Button.qml
        style/CheckBox.qml
        style/Chevron.qml
        style/ComboBox.qml
        style/ItemDelegate.qml
        style/Menu.qml
        style/MenuItem.qml
        style/MenuSeparator.qml
        style/Popup.qml
        style/ProgressBar.qml
        style/ScrollBar.qml
        style/ScrollIndicator.qml
        style/Slider.qml
        style/SpinBox.qml
        style/SplitView.qml
        style/TabBar.qml
        style/TabButton.qml
        style/TextArea.qml
        style/TextField.qml
        style/ToolTip.qml
)
set_target_properties(scstyle PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

set(SC_QML_SINGLETONS
    qml/Theme.qml
)
set_source_files_properties(${SC_QML_SINGLETONS} PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(scapp
    URI ScApp
    VERSION 1.0
    SOURCES
        AppController.h AppController.cpp
        BlueprintController.h BlueprintController.cpp
        ConfigController.h ConfigController.cpp
        DocsController.h DocsController.cpp
        LogModel.h LogModel.cpp
        LoadoutController.h LoadoutController.cpp
        FpsLoadoutController.h FpsLoadoutController.cpp
        PickerTable.h PickerTable.cpp
        MissionsController.h MissionsController.cpp
        EnhancementsController.h EnhancementsController.cpp
        ExplorerController.h ExplorerController.cpp
        GameSettingsController.h GameSettingsController.cpp
        P4kTreeModel.h P4kTreeModel.cpp
        PromptService.h PromptService.cpp
        StringTableModel.h StringTableModel.cpp
        TaskRunner.h TaskRunner.cpp
        TutorialController.h TutorialController.cpp
        UpdateController.h UpdateController.cpp
        WindowLayout.h WindowLayout.cpp
    QML_FILES
        qml/Main.qml
        ${SC_QML_SINGLETONS}
        qml/components/AppButton.qml
        qml/components/AppCheckBox.qml
        qml/components/Section.qml
        qml/components/ProgressOverlay.qml
        qml/components/PromptHost.qml
        qml/components/StatusFooter.qml
        qml/components/NavBar.qml
        qml/components/CoachMarkOverlay.qml
        qml/components/Card.qml
        qml/components/Stat.qml
        qml/components/KeyValue.qml
        qml/components/Pill.qml
        qml/components/ItemPicker.qml
        qml/components/SlotList.qml
        qml/components/StatStrip.qml
        qml/components/TabbedPanel.qml
        qml/components/PanelPage.qml
        qml/components/SavedLoadouts.qml
        qml/pages/StringsPage.qml
        qml/pages/ConfigPage.qml
        qml/pages/EnhancementsPage.qml
        qml/pages/LogPage.qml
        qml/pages/BlueprintsPage.qml
        qml/pages/MissionsPage.qml
        qml/pages/LoadoutPage.qml
        qml/pages/FpsLoadoutPage.qml
        qml/pages/GameSettingsPage.qml
        qml/pages/ExplorerPage.qml
        qml/pages/SimplePage.qml
        qml/pages/DocsPage.qml
)

file(GLOB_RECURSE SC_LANGUAGE_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/resources/languages/*)
file(GLOB_RECURSE SC_PATCH_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/resources/patches/*)
file(GLOB_RECURSE SC_DOC_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/resources/docs/*)
file(GLOB_RECURSE SC_GAMESETTINGS_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/resources/gamesettings/*)
qt_add_resources(scapp "bundled_data"
    PREFIX "/"
    BASE ${PROJECT_SOURCE_DIR}/resources
    FILES
        ${SC_LANGUAGE_FILES}
        ${SC_PATCH_FILES}
        ${SC_DOC_FILES}
        ${SC_GAMESETTINGS_FILES}
        ${PROJECT_SOURCE_DIR}/resources/tutorial.json
)

target_include_directories(scapp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(scapp PRIVATE
    sccore
    scstyleplugin
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)
sc_set_warnings(scapp)
sc_precompile(scapp <QQmlEngine> <QVariantList> <QVariantMap> <QtQml/qqmlregistration.h>)

set_target_properties(scapp PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

if(NOT WIN32)
    include(GNUInstallDirs)
    install(TARGETS scapp RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    configure_file(${PROJECT_SOURCE_DIR}/packaging/linux/app.desktop.in
                   ${CMAKE_CURRENT_BINARY_DIR}/${APP_EXE_NAME}.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${APP_EXE_NAME}.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    set(SC_ICON_DIR ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
    install(FILES ${PROJECT_SOURCE_DIR}/resources/icon/app.svg
            DESTINATION ${SC_ICON_DIR}/scalable/apps RENAME ${APP_EXE_NAME}.svg)
    foreach(_size 16x16 22x22 24x24 32x32)
        install(FILES ${PROJECT_SOURCE_DIR}/resources/icon/app-small.svg
                DESTINATION ${SC_ICON_DIR}/${_size}/apps RENAME ${APP_EXE_NAME}.svg)
    endforeach()
    set(SC_LICENSE_DIR ${CMAKE_INSTALL_DATADIR}/licenses/${APP_EXE_NAME}
        CACHE STRING "Where the license files install (packages use their package name)")
    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/NOTICE DESTINATION ${SC_LICENSE_DIR})
    install(FILES ${zstd_SOURCE_DIR}/LICENSE DESTINATION ${SC_LICENSE_DIR} RENAME zstd-BSD-3-Clause.txt)
    install(FILES ${zlib_SOURCE_DIR}/LICENSE DESTINATION ${SC_LICENSE_DIR} RENAME zlib.txt)
    install(FILES ${pugixml_SOURCE_DIR}/LICENSE.md DESTINATION ${SC_LICENSE_DIR} RENAME pugixml-MIT.txt)
    return()
endif()

install(TARGETS scapp RUNTIME DESTINATION .)
qt_generate_deploy_qml_app_script(
    TARGET scapp
    OUTPUT_SCRIPT SC_DEPLOY_SCRIPT
    NO_TRANSLATIONS
    NO_UNSUPPORTED_PLATFORM_ERROR
    DEPLOY_TOOL_OPTIONS --skip-plugin-types qmltooling
)
install(CODE [[set(QT_DEPLOY_BIN_DIR ".")]])
install(SCRIPT ${SC_DEPLOY_SCRIPT})

install(FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/NOTICE DESTINATION .)
install(FILES ${zstd_SOURCE_DIR}/LICENSE DESTINATION licenses RENAME zstd-BSD-3-Clause.txt)
install(FILES ${zlib_SOURCE_DIR}/LICENSE DESTINATION licenses RENAME zlib.txt)
install(FILES ${pugixml_SOURCE_DIR}/LICENSE.md DESTINATION licenses RENAME pugixml-MIT.txt)
get_filename_component(SC_QT_LICENSE "${QT6_INSTALL_PREFIX}/../../Licenses/LICENSE" ABSOLUTE)
if(EXISTS "${SC_QT_LICENSE}")
    install(FILES "${SC_QT_LICENSE}" DESTINATION licenses RENAME Qt-LGPL-3.0.txt)
else()
    message(WARNING "Qt license text not found at ${SC_QT_LICENSE}; add it to licenses/ by hand")
endif()
if(APP_PORTABLE)
    install(DIRECTORY DESTINATION data)
endif()
