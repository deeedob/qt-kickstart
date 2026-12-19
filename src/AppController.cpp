#include "AppController.hpp"
#include <Notify/Notification.hpp>
#include <Notify/NotificationManager.hpp>
#include <Notify/NotifyTypes.hpp>

#include <App/Gen/BuildInfo.hpp>

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QLocale>
#include <QtCore/QLoggingCategory>
#include <QtCore/QSaveFile>
#include <QtCore/QSettings>
#include <QtCore/QSysInfo>
#include <QtCore/QTranslator>
#include <QtCore/QUrl>
#include <QtGui/QDesktopServices>
#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>
#include <QtGui/QStyleHints>
#include <QtQuick/QQuickWindow>
#include <QtQuick/QSGRendererInterface>

#ifdef Q_OS_ANDROID
#  include <QtCore/QJniObject>
#  include <QtCore/qcoreapplication_platform.h>
#endif

#include <utility>

using namespace Qt::StringLiterals;

Q_STATIC_LOGGING_CATEGORY(lcApp, "app.controller")

namespace App {

RuntimeInfo::RuntimeInfo()
    : m_operatingSystem(QSysInfo::prettyProductName().simplified())
    // The release, without the vendor's build suffix: "6.18.67-android17-6-g..." is 6.18.67.
    , m_kernelVersion(QSysInfo::kernelType() + " "_L1
          + QSysInfo::kernelVersion().section(u'-', 0, 0))
    , m_cpu(QSysInfo::buildCpuArchitecture() == QSysInfo::currentCpuArchitecture()
              ? QSysInfo::buildCpuArchitecture()
              : "%1, emulated on %2"_L1.arg(QSysInfo::buildCpuArchitecture(),
                    QSysInfo::currentCpuArchitecture()))
    , m_locale(QLocale::system().name())
{
}

namespace {

    bool systemUsesDarkTheme()
    {
        if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
            return false;
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    }

    bool exportResource(const QString &resource, const QString &target)
    {
        QFile source(resource);
        if (!source.open(QIODevice::ReadOnly)) {
            qCWarning(lcApp) << "Cannot read" << resource << source.errorString();
            return false;
        }
        QDir().mkpath(QFileInfo(target).absolutePath());
        QSaveFile file(target);
        if (!file.open(QIODevice::WriteOnly) || file.write(source.readAll()) < 0
            || !file.commit()) {
            qCWarning(lcApp) << "Cannot write" << target << file.errorString();
            return false;
        }
        return true;
    }

#ifdef Q_OS_ANDROID
    // QDesktopServices hands Android a content:// URI without a MIME type, so Android offers
    // every app that takes arbitrary content instead of text viewers. Every file opened here is
    // text: set the type, through the FileProvider that Qt's Android template declares.
    bool openTextOnAndroid(const QString &path)
    {
        const QJniObject context = QNativeInterface::QAndroidApplication::context();
        const auto authority = context.callMethod<jstring>("getPackageName").toString()
            + ".qtprovider"_L1;
        const QJniObject file("java/io/File", "(Ljava/lang/String;)V",
            QJniObject::fromString(path).object<jstring>());
        const auto uri = QJniObject::callStaticObjectMethod("androidx/core/content/FileProvider",
            "getUriForFile",
            "(Landroid/content/Context;Ljava/lang/String;Ljava/io/File;)Landroid/net/Uri;",
            context.object(), QJniObject::fromString(authority).object<jstring>(), file.object());
        // QJniObject logs and clears Java exceptions; getUriForFile() throws for a path outside
        // the provider's roots, which leaves the URI invalid.
        if (!uri.isValid())
            return false;
        QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V",
            QJniObject::fromString("android.intent.action.VIEW"_L1).object<jstring>());
        intent.callObjectMethod("setDataAndType",
            "(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;", uri.object(),
            QJniObject::fromString("text/plain"_L1).object<jstring>());
        constexpr jint grantRead = 0x1; // Intent.FLAG_GRANT_READ_URI_PERMISSION
        constexpr jint newTask = 0x10'00'00'00; // Intent.FLAG_ACTIVITY_NEW_TASK
        intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", grantRead | newTask);
        context.callMethod<void>("startActivity", "(Landroid/content/Intent;)V", intent.object());
        return true;
    }
#endif

} // namespace

AppController::AppController(Locations locations, QSettings &settings,
    Notify::NotificationManager &notifications, QObject *parent)
    : QObject(parent)
    , m_locations(std::move(locations))
    , m_darkTheme(settings.contains("theme/dark"_L1)
              ? settings.value("theme/dark"_L1).toBool()
              : systemUsesDarkTheme())
    , m_settings(settings)
    , m_notifications(notifications)
{
    const auto systemLanguage = QLocale::system().language();
    setLanguage(systemLanguage == QLocale::German ? "de"_L1
            : systemLanguage == QLocale::Spanish
            ? "es"_L1
            : "en"_L1);
}

AppController::~AppController() = default;

Gen::BuildInfo AppController::buildDetails() const
{
    return Gen::buildInfo;
}

RuntimeInfo AppController::runtimeInfo() const
{
    return m_runtimeInfo;
}

QString AppController::language() const
{
    return m_language;
}

bool AppController::darkTheme() const
{
    return m_darkTheme;
}

void AppController::setLanguage(const QString &language)
{
    if (language == m_language)
        return;
    // Load first, swap second: a missing translation leaves the current language in place.
    // English needs its file too, for the plural forms of the source strings ("%n stroke(s)").
    auto translator = std::make_unique<QTranslator>();
    if (!translator->load(":/i18n/app_%1.qm"_L1.arg(language))) {
        qCWarning(lcApp) << "No translation for language" << language;
        Notify::Options options;
        options.title = tr("Language unavailable");
        options.message = tr("Could not load the translation for language %1.").arg(language);
        options.severity = Notify::Severity::Error;
        options.presentation = Notify::Presentation::Persistent;
        m_notifications.post(options, this);
        return;
    }
    if (m_translator)
        QCoreApplication::removeTranslator(m_translator.get());
    m_translator = std::move(translator);
    QCoreApplication::installTranslator(m_translator.get());
    m_language = language;
    qCInfo(lcApp) << "Language set to" << language;
    Q_EMIT languageChanged();
}

void AppController::setDarkTheme(bool darkTheme)
{
    if (darkTheme == m_darkTheme)
        return;
    m_darkTheme = darkTheme;
    m_settings.setValue("theme/dark"_L1, darkTheme);
    qCDebug(lcApp) << "Theme set to" << (darkTheme ? "dark" : "light");
    Q_EMIT darkThemeChanged();
}

bool AppController::opensFolders() const
{
    return m_locations.folders;
}

QString AppController::graphics(QQuickWindow *window) const
{
    const QSGRendererInterface *renderer = window ? window->rendererInterface() : nullptr;
    if (!renderer)
        return {};
    switch (renderer->graphicsApi()) {
    case QSGRendererInterface::OpenGL:
        return u"OpenGL"_s;
    case QSGRendererInterface::Direct3D11:
        return u"Direct3D 11"_s;
    case QSGRendererInterface::Direct3D12:
        return u"Direct3D 12"_s;
    case QSGRendererInterface::Vulkan:
        return u"Vulkan"_s;
    case QSGRendererInterface::Metal:
        return u"Metal"_s;
    case QSGRendererInterface::Software:
        return u"Software"_s;
    default:
        return {};
    }
}

QString AppController::display(QQuickWindow *window) const
{
    const QScreen *screen = window ? window->screen() : nullptr;
    if (!screen)
        return {};
    // Logical size at its scale: Qt rounds the logical size, so the physical one is inexact.
    return u"%1 × %2 @ %3× · %4 Hz"_s.arg(screen->size().width())
        .arg(screen->size().height())
        .arg(screen->devicePixelRatio(), 0, 'g', 3)
        .arg(qRound(screen->refreshRate()));
}

void AppController::openLog() const
{
    open(m_locations.log);
}

void AppController::openLicenses() const
{
    open(m_locations.licenses);
}

void AppController::open(const QString &path) const
{
    if (!QFileInfo::exists(path)) {
        qCWarning(lcApp) << "Cannot open" << path << "because it does not exist";
        return;
    }
    auto local = path;
    if (path.startsWith(":/"_L1)) {
        local = m_locations.exports.filePath(QFileInfo(path).fileName());
        if (!exportResource(path, local))
            return;
    }
#ifdef Q_OS_ANDROID
    const bool opened = openTextOnAndroid(local);
#else
    const bool opened = QDesktopServices::openUrl(QUrl::fromLocalFile(local));
#endif
    if (!opened)
        qCWarning(lcApp) << "Could not open" << local;
}

} // namespace App
