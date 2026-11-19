#include <QtGui/QFont>
#include <QtGui/QFontDatabase>
#include <QtGui/QGuiApplication>
#include <QtQuickTest/quicktest.h>

class QuickTestSetup : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    void applicationAvailable()
    {
        const int fontId = QFontDatabase::addApplicationFont(
            QStringLiteral(":/qt/qml/App/Controls/fonts/InterVariable.ttf"));
        if (fontId < 0)
            qFatal("Cannot load the bundled application font");
        QGuiApplication::setFont(
            QFont(QFontDatabase::applicationFontFamilies(fontId).constFirst()));
    }
};

QUICK_TEST_MAIN_WITH_SETUP(quicktest, QuickTestSetup)
#include "quicktest.moc"
