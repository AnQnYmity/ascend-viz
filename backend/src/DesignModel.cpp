#include "DesignModel.h"
#include "HardwareCodeGenerator.h"
#include <algorithm>
#include <QJsonArray>
#include <QSet>

DesignModel::DesignModel() {
    reset();
}

void DesignModel::reset() {
    m_dataBlocks.clear();
    m_hbmPlaces.clear();
    m_ubPlaces.clear();
    rebuildTilesFromPlacements();
    m_ops.clear();
    m_nextOp = 1;
}

bool DesignModel::inBounds(const CellRef& ref) const {
    if (ref.grid == "HBM") return ref.row >= 0 && ref.row < m_hbmRows && ref.col >= 0 && ref.col < m_hbmCols;
    if (ref.grid == "UB") return ref.row >= 0 && ref.row < m_ubRows && ref.col >= 0 && ref.col < m_ubCols;
    return false;
}

QString DesignModel::tileAt(const CellRef& ref) const {
    if (ref.grid == "HBM" && ref.row >= 0 && ref.row < m_hbmRows && ref.col >= 0 && ref.col < m_hbmCols) return m_hbmTiles[ref.row][ref.col];
    if (ref.grid == "UB" && ref.row >= 0 && ref.row < m_ubRows && ref.col >= 0 && ref.col < m_ubCols) return m_ubTiles[ref.row][ref.col];
    return QString();
}

void DesignModel::setTileAt(const CellRef& ref, const QString& tile) {
    if (ref.grid == "HBM" && ref.row >= 0 && ref.row < m_hbmRows && ref.col >= 0 && ref.col < m_hbmCols) m_hbmTiles[ref.row][ref.col] = tile;
    if (ref.grid == "UB" && ref.row >= 0 && ref.row < m_ubRows && ref.col >= 0 && ref.col < m_ubCols) m_ubTiles[ref.row][ref.col] = tile;
}

void DesignModel::rebuildTilesFromPlacements() {
    m_hbmTiles = QVector<QVector<QString>>(m_hbmRows, QVector<QString>(m_hbmCols));
    m_ubTiles = QVector<QVector<QString>>(m_ubRows, QVector<QString>(m_ubCols));
    for (const auto& place : m_hbmPlaces) {
        const int first = std::max<qint64>(0, place.startByte / m_cellBytes);
        const int last = std::min<qint64>(m_hbmCols - 1, (place.startByte + place.sizeBytes - 1) / m_cellBytes);
        for (int c = first; c <= last; ++c) {
            if (c >= 0 && c < m_hbmCols && m_hbmTiles[0][c].isEmpty()) m_hbmTiles[0][c] = place.name;
        }
    }
    for (const auto& place : m_ubPlaces) {
        const int first = std::max<qint64>(0, place.startByte / m_cellBytes);
        const int last = std::min<qint64>(m_ubCols - 1, (place.startByte + place.sizeBytes - 1) / m_cellBytes);
        for (int c = first; c <= last; ++c) {
            if (c >= 0 && c < m_ubCols && m_ubTiles[0][c].isEmpty()) m_ubTiles[0][c] = place.name;
        }
    }
}

QJsonArray DesignModel::placementsToJson(const QVector<MemoryPlacement>& placements) const {
    QJsonArray arr;
    for (const auto& place : placements) {
        QJsonObject obj;
        obj["name"] = place.name;
        obj["startByte"] = static_cast<double>(place.startByte);
        obj["sizeBytes"] = static_cast<double>(place.sizeBytes);
        arr.append(obj);
    }
    return arr;
}

QJsonArray DesignModel::segmentsToJson(const QVector<MemoryPlacement>& placements, int cols) const {
    QJsonArray cells;
    for (int c = 0; c < cols; ++c) {
        const qint64 cellStart = static_cast<qint64>(c) * m_cellBytes;
        const qint64 cellEnd = cellStart + m_cellBytes;
        QJsonArray segments;
        for (const auto& place : placements) {
            const qint64 start = std::max(cellStart, place.startByte);
            const qint64 end = std::min(cellEnd, place.startByte + place.sizeBytes);
            if (start < end) {
                QJsonObject seg;
                seg["name"] = place.name;
                seg["offset"] = static_cast<double>(start - cellStart);
                seg["length"] = static_cast<double>(end - start);
                segments.append(seg);
            }
        }
        cells.append(segments);
    }
    return cells;
}

CellRef DesignModel::cellFromJson(const QJsonObject& obj) const {
    return CellRef{obj.value("grid").toString(), obj.value("row").toInt(-1), obj.value("col").toInt(-1)};
}

QJsonObject DesignModel::cellToJson(const CellRef& ref) const {
    QJsonObject obj;
    obj["grid"] = ref.grid;
    obj["row"] = ref.row;
    obj["col"] = ref.col;
    return obj;
}

QJsonArray DesignModel::tilesToJson(const QVector<QVector<QString>>& tiles) const {
    QJsonArray rows;
    for (const auto& row : tiles) {
        QJsonArray cells;
        for (const auto& tile : row) cells.append(tile);
        rows.append(cells);
    }
    return rows;
}

bool DesignModel::loadTiles(const QJsonArray& rows, QVector<QVector<QString>>* tiles, QString* error) const {
    if (rows.size() != tiles->size()) {
        if (error) *error = "row count does not match";
        return false;
    }
    for (int r = 0; r < rows.size(); ++r) {
        const auto cells = rows[r].toArray();
        if (cells.size() != (*tiles)[r].size()) {
            if (error) *error = "column count does not match";
            return false;
        }
        for (int c = 0; c < cells.size(); ++c) (*tiles)[r][c] = cells[c].toString();
    }
    return true;
}

QJsonObject DesignModel::stateJson() const {
    QJsonObject root;
    QJsonArray dataBlocks;
    for (const auto& dataBlock : m_dataBlocks) {
        QJsonObject obj;
        obj["name"] = dataBlock.name;
        obj["dtype"] = dataBlock.dtype;
        obj["bytes"] = dataBlock.bytes;
        obj["rows"] = dataBlock.rows;
        obj["cols"] = dataBlock.cols;
        obj["layout"] = dataBlock.layout;
        obj["shape"] = dataBlock.shape;
        dataBlocks.append(obj);
    }
    root["dataBlocks"] = dataBlocks;
    QJsonObject hbm;
    hbm["rows"] = m_hbmRows;
    hbm["cols"] = m_hbmCols;
    hbm["cellBytes"] = m_cellBytes;
    hbm["tiles"] = tilesToJson(m_hbmTiles);
    hbm["placements"] = placementsToJson(m_hbmPlaces);
    hbm["segments"] = segmentsToJson(m_hbmPlaces, m_hbmCols);
    QJsonObject ub;
    ub["rows"] = m_ubRows;
    ub["cols"] = m_ubCols;
    ub["cellBytes"] = m_cellBytes;
    ub["tiles"] = tilesToJson(m_ubTiles);
    ub["placements"] = placementsToJson(m_ubPlaces);
    ub["segments"] = segmentsToJson(m_ubPlaces, m_ubCols);
    root["hbm"] = hbm;
    root["ub"] = ub;
    QJsonArray ops;
    for (const auto& op : m_ops) {
        QJsonObject obj;
        obj["id"] = op.id;
        obj["type"] = op.type;
        obj["src1"] = cellToJson(op.src1);
        if (op.src2.isValid()) obj["src2"] = cellToJson(op.src2);
        obj["dst"] = cellToJson(op.dst);
        if (op.type == "Muls") obj["scalar"] = op.scalar;
        ops.append(obj);
    }
    root["ops"] = ops;
    return root;
}

QJsonObject DesignModel::exportJson() const {
    QJsonObject root = stateJson();
    root["format"] = "AscendCHardwareStudio";
    root["version"] = 1;
    return root;
}

bool DesignModel::importJson(const QJsonObject& obj, QString* error) {
    const auto hbm = obj.value("hbm").toObject();
    const auto ub = obj.value("ub").toObject();
    m_hbmRows = hbm.value("rows").toInt(1);
    m_hbmCols = hbm.value("cols").toInt(512);
    m_ubRows = ub.value("rows").toInt(1);
    m_ubCols = ub.value("cols").toInt(192);
    if (m_hbmRows <= 0 || m_hbmCols <= 0 || m_ubRows <= 0 || m_ubCols <= 0) {
        if (error) *error = "invalid grid dimensions";
        return false;
    }
    QVector<QVector<QString>> hbmTiles(m_hbmRows, QVector<QString>(m_hbmCols));
    QVector<QVector<QString>> ubTiles(m_ubRows, QVector<QString>(m_ubCols));
    if (!loadTiles(hbm.value("tiles").toArray(), &hbmTiles, error)) return false;
    if (!loadTiles(ub.value("tiles").toArray(), &ubTiles, error)) return false;

    QVector<HardwareOp> ops;
    for (const auto& value : obj.value("ops").toArray()) {
        const auto opObj = value.toObject();
        HardwareOp op;
        op.id = opObj.value("id").toString();
        op.type = opObj.value("type").toString();
        op.src1 = cellFromJson(opObj.value("src1").toObject());
        op.src2 = cellFromJson(opObj.value("src2").toObject());
        op.dst = cellFromJson(opObj.value("dst").toObject());
        op.scalar = opObj.value("scalar").toDouble(1.0);
        if (op.id.isEmpty() || op.type.isEmpty()) {
            if (error) *error = "operation is missing id or type";
            return false;
        }
        ops.append(op);
    }
    m_dataBlocks.clear();
    for (const auto& value : obj.value("dataBlocks").toArray()) {
        const auto dataObj = value.toObject();
        DataBlock dataBlock;
        dataBlock.name = dataObj.value("name").toString().trimmed();
        dataBlock.dtype = dataObj.value("dtype").toString("float");
        dataBlock.bytes = dataObj.value("bytes").toInt(1024);
        dataBlock.rows = dataObj.value("rows").toInt(16);
        dataBlock.cols = dataObj.value("cols").toInt(16);
        dataBlock.layout = dataObj.value("layout").toString("ND");
        dataBlock.shape = dataObj.value("shape").toString("1,1,1,1");
        if (!dataBlock.name.isEmpty()) m_dataBlocks.append(dataBlock);
    }
    if (m_dataBlocks.isEmpty()) {
        QSet<QString> names;
        for (const auto& row : hbmTiles) for (const auto& name : row) if (!name.isEmpty()) names.insert(name);
        for (const auto& row : ubTiles) for (const auto& name : row) if (!name.isEmpty()) names.insert(name);
        for (const auto& name : names) m_dataBlocks.append(DataBlock{name, "float", 1024, 16, 16});
    }
    m_hbmPlaces.clear();
    m_ubPlaces.clear();
    const auto hbmPlacements = hbm.value("placements").toArray();
    const auto ubPlacements = ub.value("placements").toArray();
    if (!hbmPlacements.isEmpty() || !ubPlacements.isEmpty()) {
        for (const auto& value : hbmPlacements) {
            const auto obj = value.toObject();
            m_hbmPlaces.append(MemoryPlacement{obj.value("name").toString(), static_cast<qint64>(obj.value("startByte").toDouble()), static_cast<qint64>(obj.value("sizeBytes").toDouble())});
        }
        for (const auto& value : ubPlacements) {
            const auto obj = value.toObject();
            m_ubPlaces.append(MemoryPlacement{obj.value("name").toString(), static_cast<qint64>(obj.value("startByte").toDouble()), static_cast<qint64>(obj.value("sizeBytes").toDouble())});
        }
    } else {
        auto derivePlacements = [&](const QVector<QVector<QString>>& tiles, QVector<MemoryPlacement>& places) {
            for (int r = 0; r < tiles.size(); ++r) {
                for (int c = 0; c < tiles[r].size(); ++c) {
                    const QString name = tiles[r][c];
                    if (name.isEmpty()) continue;
                    qint64 start = static_cast<qint64>(c) * m_cellBytes;
                    while (c + 1 < tiles[r].size() && tiles[r][c + 1] == name) ++c;
                    qint64 end = static_cast<qint64>(c + 1) * m_cellBytes;
                    places.append(MemoryPlacement{name, start, end - start});
                }
            }
        };
        derivePlacements(hbmTiles, m_hbmPlaces);
        derivePlacements(ubTiles, m_ubPlaces);
    }
    m_hbmTiles = hbmTiles;
    m_ubTiles = ubTiles;
    m_ops = ops;
    m_nextOp = m_ops.size() + 1;
    rebuildTilesFromPlacements();
    return true;
}

bool DesignModel::hasDataBlock(const QString& name) const {
    for (const auto& dataBlock : m_dataBlocks) if (dataBlock.name == name) return true;
    return false;
}

QString DesignModel::nextResultName(const QString& prefix) const {
    int count = 0;
    for (const auto& op : m_ops) if (op.type == prefix) ++count;
    return QString("%1%2").arg(prefix).arg(count + 1);
}

bool DesignModel::addTransfer(const QString& engine, const CellRef& src, const CellRef& dst, QString* error) {
    if (!inBounds(src) || !inBounds(dst)) {
        if (error) *error = "cell out of bounds";
        return false;
    }
    if (engine == "MTE2" && (src.grid != "HBM" || dst.grid != "UB")) {
        if (error) *error = "MTE2 must go HBM -> UB";
        return false;
    }
    if (engine == "MTE3" && (src.grid != "UB" || dst.grid != "HBM")) {
        if (error) *error = "MTE3 must go UB -> HBM";
        return false;
    }
    if (engine != "MTE2" && engine != "MTE3") {
        if (error) *error = "unknown transfer engine";
        return false;
    }
    const QString sourceTile = tileAt(src);
    if (sourceTile.isEmpty()) {
        if (error) *error = "source cell is empty";
        return false;
    }
    HardwareOp op;
    op.id = QString("op%1").arg(m_nextOp++);
    op.type = engine;
    op.src1 = src;
    op.dst = dst;
    m_ops.append(op);
    setTileAt(dst, sourceTile);
    return true;
}

bool DesignModel::addCompute(const QString& opName, const QVector<CellRef>& inputs, const CellRef& dst, double scalar, QString* error) {
    if (opName != "Add" && opName != "Muls") {
        if (error) *error = "unknown compute unit";
        return false;
    }
    if (!inBounds(dst) || dst.grid != "UB") {
        if (error) *error = "compute output must be in UB";
        return false;
    }
    if (opName == "Add" && inputs.size() != 2) {
        if (error) *error = "Add needs two inputs";
        return false;
    }
    if (opName == "Muls" && inputs.size() != 1) {
        if (error) *error = "Muls needs one input";
        return false;
    }
    for (const auto& input : inputs) {
        if (!inBounds(input) || input.grid != "UB") {
            if (error) *error = "compute inputs must be in UB";
            return false;
        }
        if (tileAt(input).isEmpty()) {
            if (error) *error = "compute input cell is empty";
            return false;
        }
    }
    HardwareOp op;
    op.id = QString("op%1").arg(m_nextOp++);
    op.type = opName;
    op.src1 = inputs[0];
    if (inputs.size() > 1) op.src2 = inputs[1];
    op.dst = dst;
    op.scalar = scalar;
    m_ops.append(op);
    setTileAt(dst, nextResultName(opName));
    return true;
}

bool DesignModel::applyAction(const QJsonObject& action, QString* error) {
    const QString type = action.value("action").toString();
    if (type == "create_tile") {
        const QString name = action.value("name").toString().trimmed();
        if (name.isEmpty()) { if (error) *error = "data block name is empty"; return false; }
        if (hasDataBlock(name)) { if (error) *error = "data block already exists"; return false; }
        DataBlock dataBlock;
        dataBlock.name = name;
        dataBlock.dtype = action.value("dtype").toString("float");
        dataBlock.bytes = action.value("bytes").toInt(1024);
        dataBlock.rows = action.value("rows").toInt(16);
        dataBlock.cols = action.value("cols").toInt(16);
        dataBlock.layout = action.value("layout").toString("ND");
        dataBlock.shape = action.value("shape").toString("1,1,1,1");
        m_dataBlocks.append(dataBlock);
        return true;
    }
    if (type == "place") {
        const CellRef ref{action.value("grid").toString(), action.value("row").toInt(-1), action.value("col").toInt(-1)};
        const QString name = action.value("name").toString().trimmed();
        if (!inBounds(ref)) { if (error) *error = "cell out of bounds"; return false; }
        if (name.isEmpty()) { if (error) *error = "data block name is empty"; return false; }
        if (!hasDataBlock(name)) m_dataBlocks.append(DataBlock{name, "float", 1024, 16, 16, "ND"});
        const int blockBytes = [&]() {
            for (const auto& block : m_dataBlocks) if (block.name == name) return block.bytes;
            return m_cellBytes;
        }();
        auto& places = ref.grid == "HBM" ? m_hbmPlaces : m_ubPlaces;
        int& cols = ref.grid == "HBM" ? m_hbmCols : m_ubCols;
        const qint64 startByte = static_cast<qint64>(ref.col) * m_cellBytes;
        for (int i = 0; i < places.size(); ++i) if (places[i].name == name) places.removeAt(i--);
        const qint64 endByte = startByte + blockBytes;
        const int neededCols = static_cast<int>((endByte + m_cellBytes - 1) / m_cellBytes);
        if (neededCols > cols) cols = neededCols;
        places.append(MemoryPlacement{name, startByte, static_cast<qint64>(blockBytes)});
        rebuildTilesFromPlacements();
        return true;
    }
    if (type == "clear_cell") {
        const CellRef ref{action.value("grid").toString(), action.value("row").toInt(-1), action.value("col").toInt(-1)};
        if (!inBounds(ref)) { if (error) *error = "cell out of bounds"; return false; }
        const QString name = tileAt(ref);
        if (name.isEmpty()) return true;
        auto& places = ref.grid == "HBM" ? m_hbmPlaces : m_ubPlaces;
        for (int i = 0; i < places.size(); ++i) if (places[i].name == name) places.removeAt(i--);
        rebuildTilesFromPlacements();
        return true;
    }
    if (type == "transfer") {
        const CellRef src = cellFromJson(action.value("src").toObject());
        const CellRef dst = cellFromJson(action.value("dst").toObject());
        return addTransfer(action.value("engine").toString().toUpper(), src, dst, error);
    }
    if (type == "compute") {
        QVector<CellRef> inputs;
        for (const auto& value : action.value("inputs").toArray()) inputs.append(cellFromJson(value.toObject()));
        const CellRef dst = cellFromJson(action.value("dst").toObject());
        return addCompute(action.value("op").toString(), inputs, dst, action.value("scalar").toDouble(1.0), error);
    }
    if (type == "update_tile") {
        const QString name = action.value("name").toString().trimmed();
        if (name.isEmpty()) { if (error) *error = "data block name is empty"; return false; }
        bool found = false;
        for (auto& block : m_dataBlocks) {
            if (block.name == name) {
                block.dtype = action.value("dtype").toString(block.dtype);
                block.bytes = action.value("bytes").toInt(block.bytes);
                block.layout = action.value("layout").toString(block.layout);
                block.shape = action.value("shape").toString(block.shape);
                found = true;
            }
        }
        if (!found) { if (error) *error = "data block not found"; return false; }
        for (int i = 0; i < m_hbmPlaces.size(); ++i) if (m_hbmPlaces[i].name == name) m_hbmPlaces.removeAt(i--);
        for (int i = 0; i < m_ubPlaces.size(); ++i) if (m_ubPlaces[i].name == name) m_ubPlaces.removeAt(i--);
        rebuildTilesFromPlacements();
        return true;
    }
    if (type == "delete_tile") {
        const QString name = action.value("name").toString().trimmed();
        if (name.isEmpty()) { if (error) *error = "data block name is empty"; return false; }
        for (int i = 0; i < m_dataBlocks.size(); ++i) if (m_dataBlocks[i].name == name) { m_dataBlocks.removeAt(i); break; }
        for (int i = 0; i < m_hbmPlaces.size(); ++i) if (m_hbmPlaces[i].name == name) m_hbmPlaces.removeAt(i--);
        for (int i = 0; i < m_ubPlaces.size(); ++i) if (m_ubPlaces[i].name == name) m_ubPlaces.removeAt(i--);
        rebuildTilesFromPlacements();
        return true;
    }
    if (type == "resize_grid") {
        const QString grid = action.value("grid").toString();
        const int cols = action.value("cols").toInt(-1);
        if ((grid != "HBM" && grid != "UB") || cols <= 0 || cols > 16384) { if (error) *error = "invalid grid or cols"; return false; }
        int& currentCols = grid == "HBM" ? m_hbmCols : m_ubCols;
        const auto& places = grid == "HBM" ? m_hbmPlaces : m_ubPlaces;
        int neededCols = cols;
        for (const auto& place : places) {
            const int endCol = static_cast<int>((place.startByte + place.sizeBytes + m_cellBytes - 1) / m_cellBytes);
            neededCols = std::max(neededCols, endCol);
        }
        currentCols = neededCols;
        rebuildTilesFromPlacements();
        return true;
    }
    if (type == "set_cell_bytes") {
        const int bytes = action.value("bytes").toInt(1024);
        if (bytes < 32 || bytes > 1024 * 1024) { if (error) *error = "cell bytes must be between 32 and 1048576"; return false; }
        m_cellBytes = bytes;
        for (auto& place : m_hbmPlaces) {
            const int endCol = static_cast<int>((place.startByte + place.sizeBytes + m_cellBytes - 1) / m_cellBytes);
            m_hbmCols = std::max(m_hbmCols, endCol);
        }
        for (auto& place : m_ubPlaces) {
            const int endCol = static_cast<int>((place.startByte + place.sizeBytes + m_cellBytes - 1) / m_cellBytes);
            m_ubCols = std::max(m_ubCols, endCol);
        }
        rebuildTilesFromPlacements();
        return true;
    }
    if (type == "clear_ops") {
        m_ops.clear();
        m_nextOp = 1;
        return true;
    }
    if (type == "reset") {
        reset();
        return true;
    }
    if (type == "import") {
        return importJson(action.value("design").toObject(), error);
    }
    if (error) *error = "unknown action";
    return false;
}

QStringList DesignModel::validate() const {
    QStringList out;
    if (m_ops.isEmpty()) out << "operation sequence is empty";
    auto checkCell = [&](const CellRef& ref, const QString& who) {
        if (!inBounds(ref)) { out << QString("%1 references a cell out of bounds").arg(who); return false; }
        if (tileAt(ref).isEmpty()) { out << QString("%1 references an empty cell").arg(who); return false; }
        return true;
    };
    for (const auto& op : m_ops) {
        if (op.type == "MTE2") {
            if (op.src1.grid != "HBM" || op.dst.grid != "UB") out << QString("%1: MTE2 must be HBM -> UB").arg(op.id);
            checkCell(op.src1, op.id);
            checkCell(op.dst, op.id);
        } else if (op.type == "MTE3") {
            if (op.src1.grid != "UB" || op.dst.grid != "HBM") out << QString("%1: MTE3 must be UB -> HBM").arg(op.id);
            checkCell(op.src1, op.id);
            checkCell(op.dst, op.id);
        } else if (op.type == "Add") {
            if (op.src1.grid != "UB" || op.src2.grid != "UB" || op.dst.grid != "UB") out << QString("%1: Add must stay in UB").arg(op.id);
            checkCell(op.src1, op.id);
            checkCell(op.src2, op.id);
            checkCell(op.dst, op.id);
        } else if (op.type == "Muls") {
            if (op.src1.grid != "UB" || op.dst.grid != "UB") out << QString("%1: Muls must stay in UB").arg(op.id);
            checkCell(op.src1, op.id);
            checkCell(op.dst, op.id);
        } else {
            out << QString("%1: unknown operation type %2").arg(op.id, op.type);
        }
    }
    return out;
}

QString DesignModel::generateCode() const {
    return generateHardwareCode(m_ops, m_hbmCols, m_ubCols, m_cellBytes);
}