#include "ApplicationRuntime.hpp"

#include "AppController.hpp"
#include "LogSession.hpp"

#include <Notify/NotificationManager.hpp>

#include <Canvas/CanvasStore.hpp> // demo
#include <Sketchbook/SketchStorage.hpp> // demo
#include <Sketchbook/SketchbookViewModel.hpp> // demo

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QLoggingCategory>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtQml/QQmlApplicationEngine>
#include <QtQml/QQmlEngine>

#include <utility>

using namespace Qt::StringLiterals;

Q_STATIC_LOGGING_CATEGORY(lcRuntime, "app.runtime")

namespace App {

namespace {

    // The concrete locations the application uses, with every default resolved.
    struct Locations
    {
        QDir data;
        QDir logs;
        QDir licenses;
        QFileInfo settings;
    };

    Locations resolveLocations(const ApplicationRuntime::Configuration &configuration)
    {
        Locations locations;
        locations.data = QDir(configuration.dataDirectory.isEmpty()
                ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                : configuration.dataDirectory);
        locations.logs = QDir(locations.data.filePath("logs"_L1));
        locations.licenses = QDir(QCoreApplication::applicationDirPath()).filePath("licenses"_L1);
        locations.settings = configuration.settingsFile.isEmpty()
            ? QFileInfo(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation),
                  "settings.ini"_L1)
            : QFileInfo(configuration.settingsFile);
        return locations;
    }

} // namespace

ApplicationRuntime::ApplicationRuntime(const Configuration &configuration)
{
    const Locations locations = resolveLocations(configuration);

    m_logging = std::make_unique<LogSession>(locations.logs);

    m_notifications = std::make_unique<Notify::NotificationManager>();

    // demo:begin
    const auto sketchDirectory = locations.data.filePath("sketches"_L1);
    qCInfo(lcRuntime) << "Sketchbook directory:" << sketchDirectory;
    m_storage = std::make_unique<Sketchbook::SketchStorage>(sketchDirectory);
    m_canvas = std::make_unique<Canvas::CanvasStore>();
    m_sketchbook = std::make_unique<Sketchbook::SketchbookViewModel>(*m_storage, *m_canvas,
        *m_notifications);
    // demo:end

    // A configured settings file may sit in a directory that does not exist yet.
    QDir().mkpath(locations.settings.absolutePath());
    m_settings = std::make_unique<QSettings>(locations.settings.absoluteFilePath(),
        QSettings::IniFormat);
#ifdef Q_OS_ANDROID
    // No file manager can browse an Android application's folders: open single files instead.
    // The build embeds every license as one text, see app_copy_notices().
    AppController::Locations shown{ .log = m_logging->fileName(),
        .licenses = u":/licenses.txt"_s,
        .exports = locations.data,
        .folders = false };
#else
    AppController::Locations shown{ .log = locations.logs.absolutePath(),
        .licenses = locations.licenses.absolutePath(),
        .exports = locations.data };
#endif
    m_controller = std::make_unique<AppController>(std::move(shown), *m_settings, *m_notifications);

    m_engine = std::make_unique<QQmlApplicationEngine>();
}

ApplicationRuntime::~ApplicationRuntime() = default;

bool ApplicationRuntime::loadQml()
{
    QObject::connect(&*m_controller, &AppController::languageChanged, m_engine.get(),
        &QQmlEngine::retranslate);
    if (!m_engine->setExternalSingletonInstance("App"_L1, "AppController"_L1, m_controller.get())) {
        qCCritical(lcRuntime) << "Cannot register application controller";
        return false;
    }
    // The engine keeps these pointers without taking ownership, so the objects
    // must outlive it.
    m_engine->setInitialProperties({
        { "notifications"_L1, QVariant::fromValue(m_notifications.get()) },
        { "sketchbook"_L1,    QVariant::fromValue(m_sketchbook.get())    }, // demo
        { "canvas"_L1,        QVariant::fromValue(m_canvas.get())        }, // demo
    });
    m_engine->loadFromModule("App"_L1, "Main"_L1);
    if (m_engine->rootObjects().size() != 1) {
        qCCritical(lcRuntime) << "Cannot create application window";
        return false;
    }
    return true;
}

QObject *ApplicationRuntime::rootObject() const
{
    return m_engine->rootObjects().isEmpty() ? nullptr : m_engine->rootObjects().constFirst();
}

} // namespace App
