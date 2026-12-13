#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "Application.h"

namespace
{
// Ubuntu Touch describes screen density with GRID_UNIT_PX (8 px = 1 grid unit at
// scale 1.0) instead of setting a Qt scale factor. The QML layout uses plain
// pixel sizes, so translate the grid unit into QT_SCALE_FACTOR; without it the
// app renders as a tiny desktop-sized window on high-density phone screens.
void applyUbuntuTouchScaling()
{
    if (qEnvironmentVariableIsSet("QT_SCALE_FACTOR") || !qEnvironmentVariableIsSet("GRID_UNIT_PX")) {
        return;
    }
    bool ok = false;
    const double gridUnit = qEnvironmentVariable("GRID_UNIT_PX").toDouble(&ok);
    if (ok && gridUnit > 8.0) {
        qputenv("QT_SCALE_FACTOR", QByteArray::number(gridUnit / 8.0));
    }
}
}

int main(int argc, char* argv[])
{
    applyUbuntuTouchScaling();
    QGuiApplication app(argc, argv);

    // The UI draws its own backgrounds and sizes; Ubuntu Touch forces the Suru
    // style via QT_QUICK_CONTROLS_STYLE, whose large grid-unit paddings squeeze
    // the fixed-size controls. Use the plain style the layout was designed for.
    QQuickStyle::setStyle(QStringLiteral("Default"));
    // QStandardPaths builds data/cache/config paths from organization + application
    // name. The Ubuntu Touch sandbox only allows writing to folders named after the
    // click package, so use the package name and no organization.
    app.setApplicationName(QStringLiteral("foopipe.half-refactored"));
    app.setApplicationDisplayName(QStringLiteral("FooPipe"));
    app.setApplicationVersion(QStringLiteral("0.1.27"));

    FooPipeApplication foopipeApplication;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("foopipeApp"), &foopipeApplication);

    const QUrl url(QStringLiteral("qrc:/ui/Main.qml"));
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreated,
        &app,
        [url](QObject* object, const QUrl& objUrl) {
            if (!object && objUrl == url) {
                QCoreApplication::exit(-1);
            }
        },
        Qt::QueuedConnection);

    engine.load(url);
    return app.exec();
}
