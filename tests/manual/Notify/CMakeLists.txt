# The page is a static module so tst_NotificationHost can load it by URI as well.
qt_add_qml_module(man_notify_qml
    URI Notify.Playground
    STATIC
    QML_FILES Main.qml
)
target_link_libraries(man_notify_qml PRIVATE app_notify app_controls Qt::Quick)
app_target_defaults(man_notify_qml)

qt_add_executable(man_notify EXCLUDE_FROM_ALL main.cpp)
target_link_libraries(man_notify PRIVATE
    man_notify_qml man_notify_qmlplugin app_notify app_notifyplugin app_controlsplugin Qt::Quick)
app_target_defaults(man_notify)
