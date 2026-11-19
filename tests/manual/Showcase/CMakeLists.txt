qt_add_executable(showcase EXCLUDE_FROM_ALL showcase.cpp)
target_link_libraries(showcase PRIVATE app_module app_moduleplugin Qt::Test Qt::Svg)
app_target_defaults(showcase)
