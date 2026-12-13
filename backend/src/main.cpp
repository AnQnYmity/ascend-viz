#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include "StudioServer.h"

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationName("AscendC Hardware Studio Server");
    app.setApplicationVersion("0.1");

    QCommandLineParser parser;
    parser.setApplicationDescription("Local HTTP backend for AscendC Hardware Studio");
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption portOption({"p", "port"}, "HTTP port", "port", "17860");
    QCommandLineOption webOption({"w", "web-root"}, "Frontend dist directory", "path",
                                 QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("web"));
    parser.addOption(portOption);
    parser.addOption(webOption);
    parser.process(app);

    bool ok = false;
    const quint16 port = parser.value(portOption).toUShort(&ok);
    if (!ok || port == 0) {
        qCritical() << "invalid port";
        return 2;
    }
    const QString webRoot = QDir(parser.value(webOption)).absolutePath();
    StudioServer server(port, webRoot);
    if (!server.start()) {
        qCritical() << "failed to listen on" << port;
        return 1;
    }
    qInfo() << "AscendC Hardware Studio listening at" << QString("http://127.0.0.1:%1").arg(port);
    qInfo() << "web root:" << webRoot;
    return app.exec();
}