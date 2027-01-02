#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QVariantMap>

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

// Desktop monitors: follow the system's display scaling (e.g. 200 % on a
// UHD screen), and apply the "Interface size" setting on top. The setting
// lives in a small file because the database isn't open yet here.
void applyDesktopScaling()
{
    if (qEnvironmentVariableIsSet("GRID_UNIT_PX")) {
        return; // Ubuntu Touch, see above
    }
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    if (qEnvironmentVariableIsSet("QT_SCALE_FACTOR")) {
        return;
    }
    QString config = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (config.isEmpty()) {
        config = qEnvironmentVariable("HOME") + QStringLiteral("/.config");
    }
    QFile file(config + QStringLiteral("/foopipe.half-refactored/ui-scale"));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    bool ok = false;
    const double percent = QString::fromUtf8(file.readAll()).trimmed().toDouble(&ok);
    if (ok && percent >= 50.0 && percent <= 400.0 && percent != 100.0) {
        qputenv("QT_SCALE_FACTOR", QByteArray::number(percent / 100.0));
    }
}
}

int main(int argc, char* argv[])
{
    applyUbuntuTouchScaling();
    applyDesktopScaling();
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
    app.setApplicationVersion(QStringLiteral("0.2.3"));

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

    // Developer previews (scripts/ui-screenshots.sh): render the window at a
    // given size, optionally open a view / select the first result, save a
    // screenshot and quit. Unused unless FOOPIPE_SCREENSHOT is set.
    QVariantMap devOptions;
    const QString screenshotPath = qEnvironmentVariable("FOOPIPE_SCREENSHOT");
    if (!screenshotPath.isEmpty()) {
        const QStringList size = qEnvironmentVariable("FOOPIPE_WINDOW_SIZE").split(QLatin1Char('x'));
        if (size.size() == 2) {
            devOptions.insert(QStringLiteral("width"), size.at(0).toInt());
            devOptions.insert(QStringLiteral("height"), size.at(1).toInt());
        }
        devOptions.insert(QStringLiteral("view"), qEnvironmentVariableIntValue("FOOPIPE_VIEW"));
        devOptions.insert(QStringLiteral("select"), qEnvironmentVariableIntValue("FOOPIPE_SELECT_FIRST") == 1);
    }
    engine.rootContext()->setContextProperty(QStringLiteral("devOptions"), devOptions);
    // A link handed over by the system (url-dispatcher, "Exec=FooPipe %u"):
    // opened when the UI is ready (#57).
    QString launchUrl;
    for (const QString& argument : app.arguments().mid(1)) {
        if (argument.startsWith(QStringLiteral("http://")) || argument.startsWith(QStringLiteral("https://"))) {
            launchUrl = argument;
            break;
        }
    }
    engine.rootContext()->setContextProperty(QStringLiteral("launchUrl"), launchUrl);

    engine.load(url);

    if (!screenshotPath.isEmpty() && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        const int delay = qEnvironmentVariableIsSet("FOOPIPE_SCREENSHOT_DELAY")
            ? qEnvironmentVariableIntValue("FOOPIPE_SCREENSHOT_DELAY") : 8000;
        QTimer::singleShot(delay, &app, [window, screenshotPath]() {
            if (window) {
                window->grabWindow().save(screenshotPath);
            }
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
