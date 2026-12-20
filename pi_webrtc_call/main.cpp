#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "callcontroller.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);

    QQmlApplicationEngine engine;
    auto *remoteProvider = new RemoteImageProvider();
    callcontroller controller(remoteProvider);

    engine.addImageProvider("remoteprovider", remoteProvider);
    engine.rootContext()->setContextProperty("callController", &controller);

    // Ví dụ mở rộng sau này:
    // SystemMonitorController monitor;
    // engine.rootContext()->setContextProperty("systemMonitor", &monitor);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("pi_webrtc_call", "Main");

    return app.exec();
}