// #include <QGuiApplication>
// #include <QQmlApplicationEngine>

// int main(int argc, char *argv[])
// {
//     qputenv("QT_IM_MODULE", QByteArray("qtvirtualkeyboard"));

//     QGuiApplication app(argc, argv);

//     QQmlApplicationEngine engine;
//     QObject::connect(
//         &engine,
//         &QQmlApplicationEngine::objectCreationFailed,
//         &app,
//         []() { QCoreApplication::exit(-1); },
//         Qt::QueuedConnection);
//     engine.loadFromModule("pi_webrtc_call", "Main");

//     return QGuiApplication::exec();
// }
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

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("pi_webrtc_call", "Main");

    return app.exec();
}