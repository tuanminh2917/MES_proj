#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "callcontroller.h"
#include "aicontroller.h"
#include "optbrowser.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);

    QQmlApplicationEngine engine;
    auto *remoteProvider = new RemoteImageProvider();
    auto *localProvider = new RemoteImageProvider();

    engine.addImageProvider(QLatin1String("remote"), remoteProvider);
    engine.addImageProvider(QLatin1String("localcam"), localProvider);

    // Chỉ giữ lại 1 instance duy nhất và truyền đủ 2 provider
    callcontroller controller(remoteProvider, localProvider);

    // Đọc từ biến môi trường IP_SERVER, nếu chưa khai báo thì dùng mặc định 192.168.1.62
    const QString serverIp = qEnvironmentVariable("IP_SERVER", "192.168.1.62");
    engine.rootContext()->setContextProperty("serverIp", serverIp);

    engine.addImageProvider("remoteprovider", remoteProvider);
    engine.rootContext()->setContextProperty("callController", &controller);

    OptBrowser optBrowser;
    engine.rootContext()->setContextProperty("optBrowser", &optBrowser);

    // Ví dụ mở rộng sau này:
    // SystemMonitorController monitor;
    // engine.rootContext()->setContextProperty("systemMonitor", &monitor);

    auto *aiProvider = new RemoteImageProvider();
    AiController aiController(aiProvider);

    // Tự động tắt cuộc gọi khi bật AI và tắt AI khi gọi WebRTC
    QObject::connect(&aiController, &AiController::detectionStarting,
                     &controller, &callcontroller::hangUp, Qt::DirectConnection);
    QObject::connect(&controller, &callcontroller::callStarting,
                     &aiController, &AiController::stopDetection, Qt::DirectConnection);

    engine.addImageProvider("aiprovider", aiProvider);
    engine.rootContext()->setContextProperty("aiController", &aiController);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("pi_webrtc_call", "Main");

    return app.exec();
}