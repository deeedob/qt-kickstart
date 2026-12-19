# src/ is the root QML module: the composition root at the top, one folder and one QML module per
# feature below it, C++ and QML side by side. Folder, namespace and URI nest the same way:
# src/Notify is App::Notify and App.Notify. Dependencies point one way:
#   Controls     the design system, knows no feature
#   Notify       notifications, knows no feature
#   Canvas       drawing (Flux) # demo
#   Sketchbook   the list of sketches (MVVM), uses Canvas # demo
#   (this file)  the root module and the executable: composition root, logging, crash handling

add_subdirectory(Controls)
add_subdirectory(Notify)
add_subdirectory(Canvas) # demo
add_subdirectory(Sketchbook) # demo

qt_add_library(app_module STATIC)
app_target_defaults(app_module)
app_add_build_info(app_module)
get_target_property(_build_info_header app_module APP_BUILD_INFO_HEADER)

qt_add_qml_module(app_module
    URI App
    QML_FILES
        AboutDialog.qml
        AppMenu.qml
        Main.qml
    SOURCES
        AppController.cpp AppController.hpp
        ApplicationRuntime.cpp ApplicationRuntime.hpp
        LogSession.cpp LogSession.hpp
        "${_build_info_header}"
    RESOURCES
        app.svg
)
target_include_directories(app_module PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(app_module
    PUBLIC
        Qt::Quick
        app_notify
        app_canvas # demo
        app_sketchbook # demo
    PRIVATE
        cpptrace::cpptrace
        app_controls
        # Static QML plugin registration must reach every module consumer.
        app_controlsplugin
        app_notifyplugin
        app_canvasplugin # demo
        app_sketchbookplugin # demo
)

qt_add_translations(app_module
    TS_FILE_BASE app
    TS_FILE_DIR "${PROJECT_SOURCE_DIR}/i18n"
    MERGE_QT_TRANSLATIONS
    LUPDATE_OPTIONS -no-obsolete
)

qt_add_executable(app MACOSX_BUNDLE WIN32 main.cpp)
app_target_defaults(app)
app_set_icon(app app.svg)
# The executable gets its own directory: in src/ it would collide with a feature's build
# directory whenever the project and a feature share a name, as Sketchbook does on Linux.
set_target_properties(app PROPERTIES
    OUTPUT_NAME "${PROJECT_NAME}"
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin"
)
if(APPLE)
    set_target_properties(app PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER "${APP_BUNDLE_ID}"
        MACOSX_BUNDLE_BUNDLE_NAME "${APP_DISPLAY_NAME}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    )
endif()
if(ANDROID)
    # Google Play accepts an update only with a higher version code, so each version gets its
    # own: MAJOR, MINOR and PATCH with three digits each.
    math(EXPR _app_version_code
        "${PROJECT_VERSION_MAJOR} * 1000000 + ${PROJECT_VERSION_MINOR} * 1000 + ${PROJECT_VERSION_PATCH}")
    set_target_properties(app PROPERTIES
        QT_ANDROID_PACKAGE_NAME "${APP_BUNDLE_ID}"
        QT_ANDROID_APP_NAME "${APP_DISPLAY_NAME}"
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE "${_app_version_code}"
    )
endif()

target_link_libraries(app PRIVATE
    # Nothing calls QtSvg directly, but the deploy tool only ships the SVG icon plugin with it.
    Qt::Svg
    app_module
    app_moduleplugin
)
add_custom_target(run COMMAND app USES_TERMINAL VERBATIM)

app_add_qt_notices()

app_copy_notices(app)

install(TARGETS app
    BUNDLE DESTINATION .
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    # On Android the executable is a shared library that Java loads.
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)
app_archive_symbols(app)

if(WIN32)
    # The deploy tool knows Qt's DLLs but not vcpkg's.
    install(FILES "$<TARGET_RUNTIME_DLLS:app>" DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    app_configure_appimage(app)
    set(_extra_deploy_args INCLUDE_PLUGINS qwayland qsvg)
elseif(APPLE)
    # macdeployqt ships the SVG image plugin only when it recognizes QtSvg among the app's
    # libraries, and it does not recognize vcpkg's libQt6Svg.6.12.0.dylib: every icon would
    # be blank. Install the plugin and let macdeployqt fix its library references.
    set(_imageformats "${PROJECT_NAME}.app/Contents/PlugIns/imageformats")
    install(FILES "$<TARGET_FILE:Qt6::QSvgPlugin>" DESTINATION "${_imageformats}")
    set(_extra_deploy_args DEPLOY_TOOL_OPTIONS -no-strip
        "-executable=${_imageformats}/$<TARGET_FILE_NAME:Qt6::QSvgPlugin>")
endif()
qt_generate_deploy_qml_app_script(
    TARGET app
    OUTPUT_SCRIPT _deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
    NO_TRANSLATIONS
    ${_extra_deploy_args}
)
install(SCRIPT "${_deploy_script}")
