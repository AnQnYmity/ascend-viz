#include "StudioServer.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUrl>


namespace {
QString mlirToolPath() {
    const QString fromEnv = qEnvironmentVariable("ASCENDC_MLIR_OPT");
    if (!fromEnv.isEmpty()) return fromEnv;
    return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../../mlir/build/ascendc-mlir-opt");
}

QString mlirExamplesPath() {
    const QString fromEnv = qEnvironmentVariable("ASCENDC_MLIR_EXAMPLES");
    if (!fromEnv.isEmpty()) return QDir(fromEnv).absolutePath();
    return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../../mlir/examples");
}

QJsonObject analyzeMlirExample(const QString& example, int n, QString* error) {
    if (example.isEmpty() || example.contains('/') || example.contains('\\') || example.contains("..")) {
        if (error) *error = "invalid mlir example name";
        return {};
    }
    const QDir examples(mlirExamplesPath());
    const QString input = examples.absoluteFilePath(example + ".mlir");
    QFileInfo inputInfo(input);
    if (!inputInfo.exists()) {
        if (error) *error = "mlir example not found: " + input;
        return {};
    }
    const QFileInfo toolInfo(mlirToolPath());
    if (!toolInfo.exists()) {
        if (error) *error = "mlir compiler not found: " + toolInfo.absoluteFilePath();
        return {};
    }

    QTemporaryDir temp;
    if (!temp.isValid()) {
        if (error) *error = "cannot create temporary directory";
        return {};
    }
    const QString costPath = temp.filePath("cost.json");
    const QString codePath = temp.filePath("kernel.ascendc.cpp");

    QProcess process;
    process.setProgram(toolInfo.absoluteFilePath());
    process.setArguments({input, "--n=" + QString::number(n), "--cost=" + costPath, "--code=" + codePath});
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start();
    if (!process.waitForStarted(3000)) {
        if (error) *error = "cannot start mlir compiler: " + process.errorString();
        return {};
    }
    if (!process.waitForFinished(15000)) {
        process.kill();
        process.waitForFinished(1000);
        if (error) *error = "mlir compiler timeout";
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) *error = QString("mlir compiler failed: %1").arg(QString::fromUtf8(process.readAllStandardOutput()));
        return {};
    }

    QFile costFile(costPath);
    QFile codeFile(codePath);
    QFile sourceFile(input);
    if (!costFile.open(QIODevice::ReadOnly) || !codeFile.open(QIODevice::ReadOnly) || !sourceFile.open(QIODevice::ReadOnly)) {
        if (error) *error = "cannot read mlir compiler output";
        return {};
    }
    QJsonParseError parseError;
    const auto costDoc = QJsonDocument::fromJson(costFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) *error = "invalid cost JSON from mlir compiler";
        return {};
    }

    QJsonObject result;

    QProcess swimProcess;
    swimProcess.setProgram(toolInfo.absoluteFilePath());
    swimProcess.setArguments({input, "--n=" + QString::number(n), "--swimlane"});
    swimProcess.setProcessChannelMode(QProcess::MergedChannels);
    swimProcess.start();
    if (swimProcess.waitForStarted(3000) && swimProcess.waitForFinished(15000) &&
        swimProcess.exitStatus() == QProcess::NormalExit && swimProcess.exitCode() == 0) {
        QJsonParseError swimParseError;
        const auto swimDoc = QJsonDocument::fromJson(swimProcess.readAllStandardOutput(), &swimParseError);
        if (swimParseError.error == QJsonParseError::NoError) {
            result["swimlane"] = swimDoc.object();
        }
    }

    result["ok"] = true;
    result["example"] = example;
    result["n"] = n;
    result["cost"] = costDoc.object();
    result["code"] = QString::fromUtf8(codeFile.readAll());
    result["mlir"] = QString::fromUtf8(sourceFile.readAll());
    return result;
}
QString simpleAscendCLaneForLine(const QString& line) {
    const QString trimmed = line.trimmed();
    if (trimmed.startsWith("DataCopy(")) {
        const int comma = trimmed.indexOf(',');
        const QString first = comma > 0 ? trimmed.left(comma) : trimmed;
        if (first.contains("Gm") || first.contains("hbmGm")) return "MTE3";
        return "MTE2";
    }
    if (trimmed.startsWith("Add(") || trimmed.startsWith("Adds(") ||
        trimmed.startsWith("Sub(") || trimmed.startsWith("Mul(") ||
        trimmed.startsWith("Muls(") || trimmed.startsWith("Div(")) return "Vector";
    if (trimmed.startsWith("PipeBarrier") || trimmed.startsWith("SyncAll")) return "Sync";
    if (trimmed.startsWith("GlobalTensor") || trimmed.startsWith("SetGlobalBuffer") ||
        trimmed.startsWith("TPipe") || trimmed.startsWith("TBuf") ||
        trimmed.startsWith("LocalTensor") || trimmed.startsWith("InitBuffer") ||
        trimmed.startsWith("AllocTensor") || trimmed.startsWith("EnQue") ||
        trimmed.startsWith("DeQue") || trimmed.contains("SetGlobalBuffer") ||
        trimmed.contains(".InitBuffer") || trimmed.contains(".Get<") ||
        trimmed.contains("hbmOffset")) return "Scalar";
    return {};
}

QJsonObject analyzeSimpleAscendC(const QString& code, int n, QString* error) {
    if (n <= 0) {
        if (error) *error = "N 必须大于 0";
        return {};
    }
    if (code.trimmed().isEmpty()) {
        if (error) *error = "代码为空";
        return {};
    }
    const double bytes = static_cast<double>(n) * 4.0;
    const double mte2PerOp = bytes / 194.0;
    const double mte3PerOp = bytes / 346.0;
    const double vecPerOp = bytes / 346.0;
    const double syncPerOp = 20.0;

    QJsonArray events;
    double cursor = 0.0;
    int id = 0;
    const QStringList lines = code.split('\n');
    for (const QString& line : lines) {
        const QString lane = simpleAscendCLaneForLine(line);
        if (lane.isEmpty()) continue;
        double dur = 0.0;
        if (lane == "MTE2") dur = mte2PerOp;
        else if (lane == "MTE3") dur = mte3PerOp;
        else if (lane == "Vector") dur = vecPerOp;
        else if (lane == "Sync") dur = syncPerOp;
        else dur = 1.0;
        QJsonObject event;
        event["id"] = QString("evt_%1").arg(id++);
        event["lane"] = lane;
        event["label"] = line.trimmed().left(80);
        event["tile"] = 0;
        event["start_us"] = cursor / 1000.0;
        cursor += dur;
        event["end_us"] = cursor / 1000.0;
        event["duration_us"] = dur / 1000.0;
        event["kind"] = (lane == "Sync") ? "sync" : "work";
        event["deps"] = QJsonArray();
        events.append(event);
    }
    QJsonObject swim;
    swim["function"] = "generated_kernel";
    swim["mode"] = "simple-linear";
    swim["n"] = n;
    swim["tile_elems"] = 0;
    swim["tile_count"] = 1;
    swim["visible_tiles"] = 1;
    swim["lanes"] = QJsonArray{"MTE2", "Vector", "MTE3", "Scalar", "Sync"};
    swim["events"] = events;
    QJsonObject result;
    result["ok"] = true;
    result["swimlane"] = swim;
    return result;
}

QString translateDesignPath(const QString& path) {
#ifdef Q_OS_WIN
    return path;
#else
    if (path.length() >= 2 && path[1] == QLatin1Char(':')) {
        QString drive = path.left(1).toLower();
        QString rest = path.mid(2);
        rest.replace(QLatin1Char('\\'), QLatin1Char('/'));
        return QString("/mnt/%1%2").arg(drive, rest);
    }
    return path;
#endif
}

} // namespace

StudioServer::StudioServer(quint16 port, const QString& webRoot, QObject* parent)
    : QObject(parent), m_port(port), m_webRoot(QDir(webRoot).absolutePath()) {
    connect(&m_server, &QTcpServer::newConnection, this, &StudioServer::onNewConnection);
}

bool StudioServer::start() {
    return m_server.listen(QHostAddress::AnyIPv4, m_port);
}

void StudioServer::onNewConnection() {
    while (auto* socket = m_server.nextPendingConnection()) {
        m_buffers.insert(socket, QByteArray());
        connect(socket, &QTcpSocket::readyRead, this, &StudioServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
            m_buffers.remove(socket);
            socket->deleteLater();
        });
    }
}

void StudioServer::onReadyRead() {
    auto* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;
    QByteArray& buffer = m_buffers[socket];
    buffer += socket->readAll();

    const int headerEnd = buffer.indexOf("\r\n\r\n");
    if (headerEnd < 0) return;

    const QByteArray header = buffer.left(headerEnd);
    int contentLength = 0;
    for (const QByteArray& line : header.split('\n')) {
        if (line.toLower().startsWith("content-length:")) {
            contentLength = line.mid(15).trimmed().toInt();
            break;
        }
    }
    const int total = headerEnd + 4 + contentLength;
    if (buffer.size() < total) return;
    const QByteArray body = buffer.mid(headerEnd + 4, contentLength);
    m_buffers[socket].clear();
    handleRequest(socket, header, body);
}

void StudioServer::respondBytes(QTcpSocket* socket, int status, const QByteArray& contentType, const QByteArray& body) {
    QByteArray reason = status == 200 ? "OK" : status == 204 ? "No Content" : status == 400 ? "Bad Request" : status == 404 ? "Not Found" : "Error";
    QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + " " + reason + "\r\n";
    response += "Content-Type: " + contentType + "\r\n";
    response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    response += "Access-Control-Allow-Origin: *\r\n";
    response += "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
    response += "Access-Control-Allow-Headers: Content-Type\r\n";
    response += "Connection: close\r\n\r\n";
    response += body;
    socket->write(response);
    socket->flush();
    socket->disconnectFromHost();
}

void StudioServer::respondJson(QTcpSocket* socket, int status, const QJsonObject& obj) {
    respondBytes(socket, status, "application/json; charset=utf-8", QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

QString StudioServer::mimeType(const QString& path) const {
    if (path.endsWith(".html")) return "text/html; charset=utf-8";
    if (path.endsWith(".js")) return "text/javascript; charset=utf-8";
    if (path.endsWith(".css")) return "text/css; charset=utf-8";
    if (path.endsWith(".json")) return "application/json; charset=utf-8";
    if (path.endsWith(".svg")) return "image/svg+xml";
    if (path.endsWith(".png")) return "image/png";
    if (path.endsWith(".ico")) return "image/x-icon";
    if (path.endsWith(".woff2")) return "font/woff2";
    return "application/octet-stream";
}

void StudioServer::serveStatic(QTcpSocket* socket, const QString& requestPath) {
    QString relative = requestPath;
    if (relative == "/" || relative.isEmpty()) relative = "/index.html";
    relative = QUrl::fromPercentEncoding(relative.toUtf8());
    const QString root = QDir(m_webRoot).absolutePath();
    const QString path = QDir::cleanPath(root + relative);
    if (!path.startsWith(root + "/")) {
        respondBytes(socket, 404, "text/plain; charset=utf-8", "not found");
        return;
    }
    QFileInfo info(path);
    if (info.isDir()) {
        serveStatic(socket, relative + "/index.html");
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        respondBytes(socket, 404, "text/plain; charset=utf-8", "not found");
        return;
    }
    respondBytes(socket, 200, mimeType(path).toUtf8(), file.readAll());
}

void StudioServer::handleRequest(QTcpSocket* socket, const QByteArray& header, const QByteArray& body) {
    const QList<QByteArray> lines = header.split('\n');
    if (lines.isEmpty()) {
        respondBytes(socket, 400, "text/plain", "bad request");
        return;
    }
    const QList<QByteArray> requestLine = lines.first().trimmed().split(' ');
    if (requestLine.size() < 2) {
        respondBytes(socket, 400, "text/plain", "bad request");
        return;
    }
    const QByteArray method = requestLine[0];
    const QString path = QString::fromUtf8(requestLine[1]);
    if (method == "OPTIONS") {
        respondBytes(socket, 204, "text/plain", "");
        return;
    }

    auto parseBody = [&]() {
        QJsonParseError err;
        const auto doc = QJsonDocument::fromJson(body, &err);
        return err.error == QJsonParseError::NoError ? doc.object() : QJsonObject();
    };

    if (path == "/api/state" && method == "GET") {
        respondJson(socket, 200, m_model.stateJson());
        return;
    }
    if (path == "/api/export" && method == "GET") {
        respondJson(socket, 200, m_model.exportJson());
        return;
    }
    if (path == "/api/action" && method == "POST") {
        QString error;
        const bool ok = m_model.applyAction(parseBody(), &error);
        QJsonObject response = m_model.stateJson();
        response["ok"] = ok;
        if (!ok) response["error"] = error;
        respondJson(socket, ok ? 200 : 400, response);
        return;
    }
    if (path == "/api/import" && method == "POST") {
        QString error;
        const bool ok = m_model.importJson(parseBody(), &error);
        QJsonObject response = m_model.stateJson();
        response["ok"] = ok;
        if (!ok) response["error"] = error;
        respondJson(socket, ok ? 200 : 400, response);
        return;
    }
    if (path == "/api/validate" && method == "POST") {
        const auto errors = m_model.validate();
        QJsonObject response;
        response["ok"] = errors.isEmpty();
        response["errors"] = QJsonArray::fromStringList(errors);
        respondJson(socket, 200, response);
        return;
    }
    if (path == "/api/generate" && method == "POST") {
        const auto errors = m_model.validate();
        QJsonObject response;
        response["ok"] = errors.isEmpty();
        response["errors"] = QJsonArray::fromStringList(errors);
        if (errors.isEmpty()) response["code"] = m_model.generateCode();
        respondJson(socket, errors.isEmpty() ? 200 : 400, response);
        return;
    }
    if (path == "/api/mlir/examples" && method == "GET") {
        QJsonArray examples;
        const QDir dir(mlirExamplesPath());
        const auto files = dir.entryInfoList({"*.mlir"}, QDir::Files, QDir::Name);
        for (const auto& file : files) {
            QJsonObject item;
            item["id"] = file.completeBaseName();
            item["name"] = file.completeBaseName() == "vector_add" ? "串行向量加法" : "流水向量加法";
            examples.append(item);
        }
        QJsonObject response;
        response["ok"] = true;
        response["examples"] = examples;
        respondJson(socket, 200, response);
        return;
    }
    if (path == "/api/mlir/analyze" && method == "POST") {
        const auto request = parseBody();
        const QString example = request.value("example").toString();
        int n = request.value("n").toInt(130000);
        if (n <= 0) n = 130000;
        QString error;
        const QJsonObject response = analyzeMlirExample(example, n, &error);
        QJsonObject body = response;
        body["ok"] = response.value("ok").toBool(false);
        if (!body["ok"].toBool()) body["error"] = error;
        respondJson(socket, body["ok"].toBool() ? 200 : 400, body);
        return;
    }
    if (path == "/api/load-design" && method == "POST") {
        const auto request = parseBody();
        const QString rawPath = request.value("path").toString().trimmed();
        if (rawPath.isEmpty()) {
            respondJson(socket, 400, QJsonObject{{"ok", false}, {"error", "design file path is empty"}});
            return;
        }
        QFile designFile(translateDesignPath(rawPath));
        if (!designFile.open(QIODevice::ReadOnly)) {
            respondJson(socket, 400, QJsonObject{{"ok", false}, {"error", QString("cannot open design file: %1").arg(designFile.fileName())}});
            return;
        }
        QJsonParseError parseError;
        const auto doc = QJsonDocument::fromJson(designFile.readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            respondJson(socket, 400, QJsonObject{{"ok", false}, {"error", "invalid design JSON"}});
            return;
        }
        QString error;
        if (!m_model.importJson(doc.object(), &error)) {
            respondJson(socket, 400, QJsonObject{{"ok", false}, {"error", error}});
            return;
        }
        respondJson(socket, 200, m_model.stateJson());
        return;
    }

    if (path == "/api/analyze-code" && method == "POST") {
        const auto request = parseBody();
        const QString code = request.value("code").toString();
        const int n = request.value("n").toInt(0);
        QString error;
        QJsonObject response = analyzeSimpleAscendC(code, n, &error);
        if (response.value("ok").toBool(false)) {
            respondJson(socket, 200, response);
        } else {
            QJsonObject body;
            body["ok"] = false;
            body["error"] = error;
            respondJson(socket, 400, body);
        }
        return;
    }

    if (path.startsWith("/api/")) {
        respondJson(socket, 404, QJsonObject{{"ok", false}, {"error", "unknown api"}});
        return;
    }
    if (method != "GET") {
        respondBytes(socket, 404, "text/plain", "not found");
        return;
    }
    serveStatic(socket, path);
}