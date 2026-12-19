#include <ApplicationRuntime.hpp>

#include <AppController.hpp>
#include <Canvas/CanvasStore.hpp> // demo
#include <Notify/NotificationManager.hpp>
#include <Sketchbook/SketchbookViewModel.hpp> // demo

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtCore/QTemporaryDir>
#include <QtGui/QFont>
#include <QtGui/QFontDatabase>
#include <QtGui/QGuiApplication>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

using namespace Qt::StringLiterals;

class tst_ApplicationRuntime : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        const int fontId = QFontDatabase::addApplicationFont(
            u":/qt/qml/App/Controls/fonts/InterVariable.ttf"_s);
        QVERIFY(fontId >= 0);
        QGuiApplication::setFont(
            QFont(QFontDatabase::applicationFontFamilies(fontId).constFirst()));
    }

    void init()
    {
        QTest::failOnWarning();
        // The runtime resolves its paths from the standard locations, so the test
        // must redirect them before it is constructed.
        QStandardPaths::setTestModeEnabled(true);
    }

    void cleanup() { QStandardPaths::setTestModeEnabled(false); }

    void ownsTheApplicationObjects()
    {
        App::ApplicationRuntime runtime;

        QVERIFY(runtime.controller().buildDetails().gitSha().size() > 0);
        QCOMPARE(runtime.notifications().count(), 0);
        QVERIFY(!runtime.sketchbook().hasUnsavedChanges()); // demo
        QVERIFY(runtime.canvas().isEmpty()); // demo
    }

    void loadsTheRootWindow()
    {
        App::ApplicationRuntime runtime;

        QVERIFY(runtime.loadQml());

        auto *window = qobject_cast<QQuickWindow *>(runtime.rootObject());
        QVERIFY(window);
        QCOMPARE(window->objectName(), QString());
        QVERIFY(window->isVisible());
    }

    // demo:begin
    // Android sends its back gesture as Qt::Key_Back; unhandled, the app goes to the background.
    void backReturnsFromAnOpenPage()
    {
        App::ApplicationRuntime runtime;
        QVERIFY(runtime.loadQml());
        auto *window = qobject_cast<QQuickWindow *>(runtime.rootObject());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *stack = window->findChild<QQuickItem *>(u"pageStack"_s);
        QVERIFY(stack);
        runtime.sketchbook().create();
        QTRY_COMPARE(stack->property("depth").toInt(), 2);

        QTest::keyClick(window, Qt::Key_Back);

        QTRY_COMPARE(stack->property("depth").toInt(), 1);
        QVERIFY(window->isVisible());
    }
    // demo:end

    void narrowWindowCollectsHeaderActionsInAMenu()
    {
        App::ApplicationRuntime runtime;
        QVERIFY(runtime.loadQml());
        auto *window = qobject_cast<QQuickWindow *>(runtime.rootObject());
        QVERIFY(window);
        auto *menuButton = window->findChild<QQuickItem *>(u"appMenuButton"_s);
        auto *languageButton = window->findChild<QQuickItem *>(u"languageButton"_s);
        QVERIFY(menuButton);
        QVERIFY(languageButton);
        QVERIFY(!menuButton->isVisible());

        window->resize(360, 640);

        QTRY_VERIFY(menuButton->isVisible());
        QVERIFY(!languageButton->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
            menuButton->mapToScene({ menuButton->width() / 2, menuButton->height() / 2 })
                .toPoint());
        auto *about = window->findChild<QQuickItem *>(u"aboutItem"_s);
        QVERIFY(about);
        QTRY_VERIFY(about->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
            about->mapToScene({ about->width() / 2, about->height() / 2 }).toPoint());
        auto *dialog = window->findChild<QObject *>(u"aboutDialog"_s);
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        // Read from the rendering window when the dialog opens.
        QVERIFY(!dialog->property("graphics").toString().isEmpty());
        QVERIFY(dialog->property("display").toString().contains(u"Hz"_s));
    }

    void usesTheConfiguredDirectories()
    {
        QTemporaryDir directory;
        const auto dataDirectory = directory.filePath("data"_L1);
        const auto settingsFile = directory.filePath("config/settings.ini"_L1);

        {
            App::ApplicationRuntime runtime{
                App::ApplicationRuntime::Configuration{
                                                       .dataDirectory = dataDirectory,
                                                       .settingsFile = settingsFile,
                                                       }
            };
            runtime.controller().setDarkTheme(true);
            QVERIFY(QFileInfo(QDir(dataDirectory).filePath("logs"_L1)).exists());
        }
        // QSettings flushes when it is destroyed.
        QVERIFY2(QFile::exists(settingsFile), qPrintable(settingsFile));
        QSettings file(settingsFile, QSettings::IniFormat);
        QCOMPARE(file.value("theme/dark"_L1).toBool(), true);
    }

    void resolvesTheDefaultLocations()
    {
        const QDir data(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
        const QDir config(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
        const auto settingsFile = config.filePath("settings.ini"_L1);
        // A previous run may have left a setting behind.
        QSettings previous(settingsFile, QSettings::IniFormat);
        previous.clear();

        {
            App::ApplicationRuntime runtime;
            runtime.controller().setDarkTheme(true);
            QVERIFY(runtime.controller().darkTheme());
            QVERIFY(QDir(data.filePath("logs"_L1)).exists());
        }
        // QSettings flushes when it is destroyed.
        QVERIFY2(QFile::exists(settingsFile), qPrintable(settingsFile));
        QSettings file(settingsFile, QSettings::IniFormat);
        QCOMPARE(file.value("theme/dark"_L1).toBool(), true);
    }
};

QTEST_MAIN(tst_ApplicationRuntime)
#include "tst_ApplicationRuntime.moc"
