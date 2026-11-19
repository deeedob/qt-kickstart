#include <App/AppController.hpp>
#include <App/ApplicationRuntime.hpp>
#include <Canvas/CanvasStore.hpp>
#include <Notify/Notification.hpp>
#include <Notify/NotificationManager.hpp>
#include <Sketchbook/SketchStorage.hpp>
#include <Sketchbook/SketchbookViewModel.hpp>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QRegularExpression>
#include <QtCore/QTemporaryDir>
#include <QtGui/QFont>
#include <QtGui/QFontDatabase>
#include <QtGui/QGuiApplication>
#include <QtQuick/QQuickWindow>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

using namespace Qt::StringLiterals;

namespace {

// The runtime puts the sketches into <data>/sketches. Making that path a
// regular file makes every save fail, which is what the recovery flow reacts to.
void blockStorage(QTemporaryDir &directory)
{
    QFile blocker(directory.filePath("sketches"_L1));
    if (blocker.open(QIODevice::WriteOnly))
        blocker.close();
}

struct MainFixture
{
    QTemporaryDir directory;
    App::ApplicationRuntime runtime;
    QQuickWindow *window = nullptr;


    explicit MainFixture(bool blockedStorage = false)
        : runtime(App::ApplicationRuntime::Configuration{
              .dataDirectory = directory.path(),
              .settingsFile = directory.filePath("settings.ini"_L1),
          })
    {
        if (blockedStorage)
            blockStorage(directory);
        runtime.controller().setLanguage("en"_L1);
        if (runtime.loadQml())
            window = qobject_cast<QQuickWindow *>(runtime.rootObject());
    }
};

} // namespace

class tst_CloseRecovery : public QObject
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

    void init() { QTest::failOnWarning(); }

    void healthyPendingSaveWaitsBeforeClosing()
    {
        MainFixture fixture;
        QVERIFY(fixture.window);
        auto &sketchbook = fixture.runtime.sketchbook();
        QTRY_VERIFY(sketchbook.initialized());

        sketchbook.create();
        QVERIFY(sketchbook.hasUnsavedChanges());
        fixture.window->close();

        QVERIFY(fixture.window->isVisible());
        QTRY_VERIFY(!fixture.window->isVisible());
    }

    void repeatedSaveFailuresReuseOneRecoveryDecision()
    {
        MainFixture fixture(true);
        QVERIFY(fixture.window);
        auto &sketchbook = fixture.runtime.sketchbook();
        auto &notifications = fixture.runtime.notifications();
        auto &canvas = fixture.runtime.canvas();
        QTRY_VERIFY(sketchbook.initialized());
        QSignalSpy saves(&fixture.runtime.storage(),
            &App::Sketchbook::SketchStorage::mutationFinished);

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Cannot save.*"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Save sketch failed.*"_s));
        sketchbook.create();
        QTRY_COMPARE(saves.count(), 1);
        QTRY_COMPARE(notifications.count(), 1);
        auto *recovery = qvariant_cast<App::Notify::Notification *>(notifications.data(
            notifications.index(0), App::Notify::NotificationManager::NotificationRole));
        QVERIFY(recovery);

        fixture.window->close();
        QCOMPARE(notifications.currentDecision(), recovery);
        recovery->dismiss();
        QTRY_VERIFY(!notifications.currentDecision());
        QTRY_COMPARE(notifications.count(), 1);
        recovery = qvariant_cast<App::Notify::Notification *>(notifications.data(
            notifications.index(0), App::Notify::NotificationManager::NotificationRole));
        QVERIFY(recovery);
        fixture.window->close();
        QCOMPARE(notifications.currentDecision(), recovery);
        const auto recoveryId = recovery->id();

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Cannot save.*"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Save sketch failed.*"_s));
        canvas.addStroke(
            {
                { 0,  0  },
                { 10, 10 }
        },
            Qt::black);
        QTRY_COMPARE(saves.count(), 2);
        QCOMPARE(recovery->id(), recoveryId);
        QCOMPARE(recovery->presentation(), App::Notify::Presentation::Decision);

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Cannot save.*"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Save sketch failed.*"_s));
        canvas.addStroke(
            {
                { 20, 0  },
                { 30, 10 }
        },
            Qt::black);
        QTRY_COMPARE(saves.count(), 3);
        QCOMPARE(notifications.currentDecision(), recovery);

        recovery->choose(recovery->actions().at(2).id);
        QTRY_VERIFY(!notifications.currentDecision());
        QVERIFY(fixture.window->isVisible());

        fixture.window->close();
        QVERIFY(notifications.currentDecision());
        notifications.currentDecision()->choose(
            notifications.currentDecision()->actions().at(1).id);
        QTRY_VERIFY(!fixture.window->isVisible());
    }

    void retryRecoverySavesBeforeClosing()
    {
        MainFixture fixture(true);
        QVERIFY(fixture.window);
        auto &sketchbook = fixture.runtime.sketchbook();
        QTRY_VERIFY(sketchbook.initialized());
        QSignalSpy saves(&fixture.runtime.storage(),
            &App::Sketchbook::SketchStorage::mutationFinished);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Cannot save.*"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Save sketch failed.*"_s));
        sketchbook.create();
        QTRY_COMPARE(saves.count(), 1);
        fixture.window->close();
        auto *decision = fixture.runtime.notifications().currentDecision();
        QVERIFY(decision);
        QVERIFY(QFile::remove(fixture.directory.filePath("sketches"_L1)));

        decision->choose(decision->actions().front().id);

        QTRY_VERIFY(!fixture.window->isVisible());
        const auto id = sketchbook.model()->entry(0).id;
        QVERIFY(QFile::exists(fixture.directory.filePath(u"sketches/%1.json"_s.arg(id))));
    }
};

QTEST_MAIN(tst_CloseRecovery)
#include "tst_CloseRecovery.moc"
