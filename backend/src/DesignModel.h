#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include "HardwareModel.h"

class DesignModel {
public:
    DesignModel();

    QJsonObject stateJson() const;
    QJsonObject exportJson() const;
    bool importJson(const QJsonObject& obj, QString* error = nullptr);

    bool applyAction(const QJsonObject& action, QString* error = nullptr);
    QStringList validate() const;
    QString generateCode() const;
    void reset();

    int hbmRows() const { return m_hbmRows; }
    int hbmCols() const { return m_hbmCols; }
    int ubRows() const { return m_ubRows; }
    int ubCols() const { return m_ubCols; }
    int cellBytes() const { return m_cellBytes; }

private:
    bool inBounds(const CellRef& ref) const;
    QString tileAt(const CellRef& ref) const;
    void setTileAt(const CellRef& ref, const QString& tile);
    CellRef cellFromJson(const QJsonObject& obj) const;
    QJsonObject cellToJson(const CellRef& ref) const;
    QJsonArray tilesToJson(const QVector<QVector<QString>>& tiles) const;
    bool loadTiles(const QJsonArray& rows, QVector<QVector<QString>>* tiles, QString* error) const;
    bool addTransfer(const QString& engine, const CellRef& src, const CellRef& dst, QString* error);
    bool addCompute(const QString& op, const QVector<CellRef>& inputs, const CellRef& dst, double scalar, QString* error);
    QString nextResultName(const QString& prefix) const;
    bool hasDataBlock(const QString& name) const;
    void rebuildTilesFromPlacements();
    QJsonArray placementsToJson(const QVector<MemoryPlacement>& placements) const;
    QJsonArray segmentsToJson(const QVector<MemoryPlacement>& placements, int cols) const;

    int m_hbmRows = 1;
    int m_hbmCols = 4096;
    int m_ubRows = 1;
    int m_ubCols = 1024;
    int m_cellBytes = 1024;
    int m_nextOp = 1;
    QVector<DataBlock> m_dataBlocks;
    QVector<QVector<QString>> m_hbmTiles;
    QVector<QVector<QString>> m_ubTiles;
    QVector<MemoryPlacement> m_hbmPlaces;
    QVector<MemoryPlacement> m_ubPlaces;
    QVector<HardwareOp> m_ops;
};