#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>

#include <memory>

QT_FORWARD_DECLARE_CLASS(QSettings)
QT_FORWARD_DECLARE_CLASS(QQmlApplicationEngine)

namespace App {

class AppController;
class LogSession;

namespace Notify {
    class NotificationManager;
}

// demo:begin
namespace Canvas {
    class CanvasStore;
}

namespace Sketchbook {
    class SketchbookViewModel;
    class SketchStorage;
}
// demo:end

// Owns the application: the services, the view models, the controller and the
// QML engine. It is the only place that knows how these objects fit together.
//
// The default configuration resolves every path from the application's own
// standard locations. A test configures a different one and gets the same
// graph, built the same way.
class ApplicationRuntime
{
public:
    struct Configuration
    {
        // Where sketches and logs live. Empty means the standard data location.
        QString dataDirectory;
        // Where the settings file lives. Empty means the standard config location.
        QString settingsFile;
    };

    explicit ApplicationRuntime(const Configuration &configuration = {});
    ~ApplicationRuntime();

    ApplicationRuntime(const ApplicationRuntime &) = delete;
    ApplicationRuntime &operator=(const ApplicationRuntime &) = delete;
    ApplicationRuntime(ApplicationRuntime &&) = delete;
    ApplicationRuntime &operator=(ApplicationRuntime &&) = delete;

    // Loads the root window. Returns false when QML could not be created.
    [[nodiscard]] bool loadQml();

    // The root object of the loaded window, or nullptr after a failed load.
    [[nodiscard]] QObject *rootObject() const;

    [[nodiscard]] App::AppController &controller() { return *m_controller; }
    [[nodiscard]] Notify::NotificationManager &notifications() { return *m_notifications; }

    [[nodiscard]] Canvas::CanvasStore &canvas() { return *m_canvas; } // demo
    [[nodiscard]] Sketchbook::SketchbookViewModel &sketchbook() { return *m_sketchbook; } // demo
    [[nodiscard]] Sketchbook::SketchStorage &storage() { return *m_storage; } // demo

private:
    // Declared before their users, so they outlive them. Members are destroyed
    // in reverse declaration order.
    std::unique_ptr<LogSession> m_logging;
    std::unique_ptr<Sketchbook::SketchStorage> m_storage; // demo
    std::unique_ptr<Canvas::CanvasStore> m_canvas; // demo
    std::unique_ptr<Notify::NotificationManager> m_notifications;
    std::unique_ptr<Sketchbook::SketchbookViewModel> m_sketchbook; // demo
    std::unique_ptr<QSettings> m_settings;
    std::unique_ptr<AppController> m_controller;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
};

} // namespace App
