# Tests for src/, mirroring its folders: the root module's tests here, a feature's in its
# folder. Libraries in libs/ carry their own tests.
#   C++   Qt Test, one executable per class
#   QML   Qt Quick Test, one tst_*.qml file per component, run by app_add_quick_test()

set_directory_properties(PROPERTIES QT_EXCLUDE_FROM_TRANSLATION ON)

# Qt finds its plugins and QML modules relative to its own libraries. On Windows, vcpkg copies
# those next to each test, where Qt then finds no platform plugin and aborts into a dialog that
# hangs the run, so the tests name both directories. The QML plugins also load Qt libraries the
# test does not link, so Qt's own DLL directory goes on PATH there.
function(app_set_test_environment name)
    set_tests_properties(${name} PROPERTIES ENVIRONMENT
        "QT_QPA_FONTDIR=${PROJECT_SOURCE_DIR}/src/Controls/fonts;QT_PLUGIN_PATH=${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS};QML_IMPORT_PATH=${QT6_INSTALL_PREFIX}/${QT6_INSTALL_QML}")
    if(WIN32)
        cmake_path(NATIVE_PATH QT6_INSTALL_PREFIX qtPrefix)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${qtPrefix}\\${QT6_INSTALL_BINS}")
    endif()
endfunction()

function(app_add_qt_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    qt_add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE Qt::Test ${arg_LIBRARIES})
    app_target_defaults(${name})
    add_test(NAME ${name} COMMAND ${name})
    app_set_test_environment(${name})
endfunction()

# Static QML modules register only when their plugin is linked: pass the *plugin targets.
function(app_add_quick_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "QML_FILES;LIBRARIES")
    qt_add_executable(${name} "${PROJECT_SOURCE_DIR}/tests/quicktest.cpp" ${arg_QML_FILES})
    target_compile_definitions(${name} PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${name} PRIVATE Qt::QuickTest ${arg_LIBRARIES})
    app_target_defaults(${name})
    add_test(NAME ${name} COMMAND ${name})
    app_set_test_environment(${name})
endfunction()

add_subdirectory(Notify)
add_subdirectory(Canvas) # demo
add_subdirectory(Sketchbook) # demo
add_subdirectory(Controls)

app_add_qt_test(tst_LogSession SOURCES tst_LogSession.cpp LIBRARIES app_module)

app_add_qt_test(tst_ApplicationRuntime SOURCES tst_ApplicationRuntime.cpp
    LIBRARIES app_module app_moduleplugin)

# demo:begin
app_add_qt_test(tst_CloseRecovery SOURCES tst_CloseRecovery.cpp
    LIBRARIES app_module app_moduleplugin)
# demo:end

app_add_qt_test(tst_AppController
    SOURCES
        tst_AppController.cpp
    LIBRARIES
        app_module
        app_moduleplugin
)

add_subdirectory(manual/Notify)
add_subdirectory(manual/Showcase) # demo
