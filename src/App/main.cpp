#include "ApplicationRuntime.hpp"

#include <App/Gen/BuildInfo.hpp>

#include <QtGui/QGuiApplication>
#include <QtGui/QSurfaceFormat>

#include <cstdlib>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QGuiApplication::setApplicationName(App::Gen::buildInfo.name());
    QGuiApplication::setApplicationDisplayName(App::Gen::buildInfo.displayName());
    QGuiApplication::setApplicationVersion(App::Gen::buildInfo.version());

    // Multisampling smooths the edges of the strokes the canvas draws as scene graph geometry.
    auto format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);

    QGuiApplication application(argc, argv);

    App::ApplicationRuntime runtime;
    if (!runtime.loadQml())
        return EXIT_FAILURE;

    return QGuiApplication::exec();
}
