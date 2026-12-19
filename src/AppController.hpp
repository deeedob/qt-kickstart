#pragma once

#include <App/Gen/BuildInfo.hpp>

#include <QtCore/QDir>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQuick/QQuickWindow>

#include <memory>

QT_FORWARD_DECLARE_CLASS(QSettings)
QT_FORWARD_DECLARE_CLASS(QTranslator)
namespace App::Notify {
class NotificationManager;
}

namespace App {

struct RuntimeInfo
{
    Q_GADGET
    QML_VALUE_TYPE(runtimeInfo)
    Q_PROPERTY(QString operatingSystem READ operatingSystem CONSTANT FINAL)
    Q_PROPERTY(QString kernelVersion READ kernelVersion CONSTANT FINAL)
    Q_PROPERTY(QString cpu READ cpu CONSTANT FINAL)
    Q_PROPERTY(QString locale READ locale CONSTANT FINAL)

public:
    RuntimeInfo();

    [[nodiscard]] const QString &operatingSystem() const { return m_operatingSystem; }
    [[nodiscard]] const QString &kernelVersion() const { return m_kernelVersion; }
    // The build's architecture, and the CPU's when it differs: emulation such as Rosetta 2.
    [[nodiscard]] const QString &cpu() const { return m_cpu; }
    [[nodiscard]] const QString &locale() const { return m_locale; }

private:
    QString m_operatingSystem;
    QString m_kernelVersion;
    QString m_cpu;
    QString m_locale;
};

class AppController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    QML_UNCREATABLE("Created in main() and registered with setExternalSingletonInstance()")
    Q_PROPERTY(App::Gen::BuildInfo buildDetails READ buildDetails CONSTANT FINAL)
    Q_PROPERTY(App::RuntimeInfo runtimeInfo READ runtimeInfo CONSTANT FINAL)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged FINAL)
    Q_PROPERTY(bool darkTheme READ darkTheme WRITE setDarkTheme NOTIFY darkThemeChanged FINAL)
    Q_PROPERTY(bool opensFolders READ opensFolders CONSTANT FINAL)

public:
    // What openLog() and openLicenses() show: folders, or single files where no file manager
    // can browse the application's folders (Android). A resource path (":/...") is copied to
    // `exports` first, because other applications cannot read resources.
    struct Locations
    {
        QString log;
        QString licenses;
        QDir exports;
        bool folders = true;
    };

    explicit AppController(Locations locations, QSettings &settings,
        Notify::NotificationManager &notifications, QObject *parent = nullptr);
    ~AppController() override;

    [[nodiscard]] Gen::BuildInfo buildDetails() const;
    [[nodiscard]] RuntimeInfo runtimeInfo() const;
    [[nodiscard]] QString language() const;
    [[nodiscard]] bool darkTheme() const;
    [[nodiscard]] bool opensFolders() const;
    // Loads the embedded translation for an ISO 639 language code, e.g. "en" or "de".
    void setLanguage(const QString &language);
    void setDarkTheme(bool darkTheme);

    // The graphics API, and the screen the window is on; read once the window renders.
    Q_INVOKABLE QString graphics(QQuickWindow *window) const;
    Q_INVOKABLE QString display(QQuickWindow *window) const;
    Q_INVOKABLE void openLog() const;
    Q_INVOKABLE void openLicenses() const;

Q_SIGNALS:
    void languageChanged();
    void darkThemeChanged();

private:
    void open(const QString &path) const;

    Locations m_locations;
    RuntimeInfo m_runtimeInfo;
    QString m_language;
    bool m_darkTheme = false;
    QSettings &m_settings;
    Notify::NotificationManager &m_notifications;
    std::unique_ptr<QTranslator> m_translator;
};

} // namespace App
