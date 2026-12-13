#pragma once
#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QString>
#include "DesignModel.h"

class QTcpSocket;

class StudioServer : public QObject {
    Q_OBJECT
public:
    explicit StudioServer(quint16 port, const QString& webRoot, QObject* parent = nullptr);
    bool start();
    quint16 port() const { return m_port; }

private slots:
    void onNewConnection();
    void onReadyRead();

private:
    void handleRequest(QTcpSocket* socket, const QByteArray& header, const QByteArray& body);
    void respondJson(QTcpSocket* socket, int status, const QJsonObject& obj);
    void respondBytes(QTcpSocket* socket, int status, const QByteArray& contentType, const QByteArray& body);
    void serveStatic(QTcpSocket* socket, const QString& path);
    QString mimeType(const QString& path) const;

    DesignModel m_model;
    QTcpServer m_server;
    quint16 m_port;
    QString m_webRoot;
    QHash<QTcpSocket*, QByteArray> m_buffers;
};