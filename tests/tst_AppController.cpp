#include <App/Gen/BuildInfo.hpp>
#include <AppController.hpp>
#include <Notify/Notification.hpp>
#include <Notify/NotificationManager.hpp>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QLibraryInfo>
#include <QtCore/QLocale>
#include <QtCore/QMetaProperty>
#include <QtCore/QRegularExpression>
#include <QtCore/QSettings>
#include <QtCore/QSysInfo>
#include <QtCore/QTemporaryDir>
#include <QtGui/QDesktopServices>
#include <QtGui/QGuiApplication>
#include <QtQml/QQmlComponent>
#include <QtQml/QQmlEngine>
#include <QtTest/QTest>

using namespace Qt::StringLiterals;

namespace {

App::AppController::Locations locations(const QTemporaryDir &dir)
{
    return {
        .log = dir.filePath("logs"_L1),
        .licenses = dir.path(),
        .exports = QDir(dir.filePath("exports"_L1)),
    };
}

} // namespace

class tst_AppController : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        QTest::failOnWarning();
        m_openedUrl.clear();
    }

    void cleanup() { QDesktopServices::unsetUrlHandler("file"_L1); }

    void opensTheLicensesDirectory()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        settings.setValue("theme/dark"_L1, false);
        App::Notify::NotificationManager notifications;
        App::AppController controller(locations(dir), settings, notifications);
        QDesktopServices::setUrlHandler("file"_L1, this, "recordOpenedUrl");

        controller.openLicenses();

        QCOMPARE(m_openedUrl, QUrl::fromLocalFile(dir.path()));
        QVERIFY(controller.opensFolders());
    }

    void opensTheLogsDirectory()
    {
        QTemporaryDir dir;
        const auto appLocations = locations(dir);
        QVERIFY(QDir().mkpath(appLocations.log));
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        settings.setValue("theme/dark"_L1, false);
        App::Notify::NotificationManager notifications;
        App::AppController controller(appLocations, settings, notifications);
        QDesktopServices::setUrlHandler("file"_L1, this, "recordOpenedUrl");

        controller.openLog();

        QCOMPARE(m_openedUrl, QUrl::fromLocalFile(appLocations.log));
    }

    // Android shows the licenses as one embedded text, which other apps cannot read in place.
    void opensACopyOfAResource()
    {
        QTemporaryDir dir;
        auto shown = locations(dir);
        shown.licenses = u":/qt/qml/App/app.svg"_s;
        shown.folders = false;
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        App::Notify::NotificationManager notifications;
        App::AppController controller(shown, settings, notifications);
        QDesktopServices::setUrlHandler("file"_L1, this, "recordOpenedUrl");

        controller.openLicenses();

        const auto copy = shown.exports.filePath("app.svg"_L1);
        QCOMPARE(m_openedUrl, QUrl::fromLocalFile(copy));
        QFile copied(copy);
        QFile resource(shown.licenses);
        QVERIFY(copied.open(QIODevice::ReadOnly));
        QVERIFY(resource.open(QIODevice::ReadOnly));
        QCOMPARE(copied.readAll(), resource.readAll());
        QVERIFY(!controller.opensFolders());
    }

    void missingLocationOpensNothing()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        App::Notify::NotificationManager notifications;
        App::AppController controller(locations(dir), settings, notifications);
        QDesktopServices::setUrlHandler("file"_L1, this, "recordOpenedUrl");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Cannot open .*logs"_s));

        controller.openLog();

        QVERIFY(m_openedUrl.isEmpty());
    }

    void missingTranslationIsLoggedAndRetained()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        App::Notify::NotificationManager notifications;
        App::AppController controller(locations(dir), settings, notifications);
        const auto initialLanguage = controller.language();
        QTest::ignoreMessage(QtWarningMsg,
            QRegularExpression(u"No translation for language.*unsupported"_s));

        controller.setLanguage("unsupported"_L1);

        QCOMPARE(controller.language(), initialLanguage);
        QCOMPARE(notifications.count(), 1);
        auto *notification = notifications
                                 .data(notifications.index(0),
                                     App::Notify::NotificationManager::NotificationRole)
                                 .value<App::Notify::Notification *>();
        QVERIFY(notification);
        QCOMPARE(notification->severity(), App::Notify::Severity::Error);
        QCOMPARE(notification->presentation(), App::Notify::Presentation::Persistent);
    }

    void persistsTheThemeChoice()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        settings.setValue("theme/dark"_L1, false);
        App::Notify::NotificationManager notifications;
        App::AppController controller(locations(dir), settings, notifications);

        controller.setDarkTheme(true);

        QVERIFY(controller.darkTheme());
        QCOMPARE(settings.value("theme/dark"_L1).toBool(), true);
    }

    void exposesStructuredBuildDetails()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        App::Notify::NotificationManager notifications;
        App::AppController controller(locations(dir), settings, notifications);

        const auto details = controller.buildDetails();
        QVERIFY(!details.gitSha().isEmpty());
        QVERIFY(!details.buildType().isEmpty());
        QCOMPARE(details.qtVersion(), QString::fromLatin1(QT_VERSION_STR));
        QCOMPARE(details.sharedQt(), QLibraryInfo::isSharedBuild());
        // Short enough for one line on a phone.
        QVERIFY2(QRegularExpression(u"^\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}$"_s)
                     .match(details.buildTimestamp())
                     .hasMatch(),
            qPrintable(details.buildTimestamp()));
        QVERIFY2(
            QRegularExpression(u"^\\S+ \\d+(\\.\\d+){0,2}$"_s).match(details.compiler()).hasMatch(),
            qPrintable(details.compiler()));
        QVERIFY2(QRegularExpression(u"^(macos|windows|linux|android)-(arm64|x86_64)$"_s)
                     .match(details.system())
                     .hasMatch(),
            qPrintable(details.system()));
        const App::RuntimeInfo runtime = controller.runtimeInfo();
        QCOMPARE(runtime.operatingSystem(), QSysInfo::prettyProductName().simplified());
        QVERIFY(runtime.kernelVersion().startsWith(QSysInfo::kernelType() + " "_L1));
        QVERIFY(!runtime.kernelVersion().contains(u'-'));
        QVERIFY(runtime.cpu().startsWith(QSysInfo::buildCpuArchitecture()));
        QCOMPARE(runtime.locale(), QLocale::system().name());
    }

    void exposesGeneratedBuildInfo()
    {
        const auto &meta = App::Gen::BuildInfo::staticMetaObject;
        QVERIFY(meta.indexOfProperty("gitSha") >= 0);
        QVERIFY(meta.indexOfProperty("qtVersion") >= 0);
        QVERIFY(meta.indexOfProperty("sharedQt") >= 0);
    }

    void qmlReadsGeneratedBuildInfo()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.ini"_L1), QSettings::IniFormat);
        App::Notify::NotificationManager notifications;
        App::AppController controller(locations(dir), settings, notifications);
        QQmlEngine engine;
        engine.setExternalSingletonInstance("App"_L1, "AppController"_L1, &controller);
        QQmlComponent component(&engine);
        component.setData(R"(
            pragma ComponentBehavior: Bound

            import QtQml

            import App

            QtObject {
                property string sha: AppController.buildDetails.gitSha
                property runtimeInfo info: AppController.runtimeInfo
                property string osName: info.operatingSystem
                property string kernel: info.kernelVersion
                property string cpu: info.cpu
                property string locale: info.locale
                property bool shared: AppController.buildDetails.sharedQt
            }
        )",
            QUrl());
        const std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        QCOMPARE(object->property("sha").toString(), App::Gen::buildInfo.gitSha());
        QCOMPARE(object->property("osName").toString(), QSysInfo::prettyProductName());
        QCOMPARE(object->property("kernel").toString(), controller.runtimeInfo().kernelVersion());
        QCOMPARE(object->property("cpu").toString(), controller.runtimeInfo().cpu());
        QCOMPARE(object->property("locale").toString(), QLocale::system().name());
        QCOMPARE(object->property("shared").toBool(), QLibraryInfo::isSharedBuild());
    }

    void recordOpenedUrl(const QUrl &url) { m_openedUrl = url; }

private:
    QUrl m_openedUrl;
};

QTEST_GUILESS_MAIN(tst_AppController)
#include "tst_AppController.moc"
