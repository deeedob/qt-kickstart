app_add_qt_test(tst_LogSession SOURCES tst_LogSession.cpp LIBRARIES app_module)

app_add_qt_test(tst_ApplicationRuntime SOURCES tst_ApplicationRuntime.cpp
    LIBRARIES app_module app_moduleplugin)

app_add_qt_test(tst_CloseRecovery SOURCES tst_CloseRecovery.cpp
    LIBRARIES app_module app_moduleplugin)

app_add_qt_test(tst_AppController
    SOURCES
        tst_AppController.cpp
    LIBRARIES
        app_module
        app_moduleplugin
)
