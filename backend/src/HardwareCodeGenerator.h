#pragma once
#include <QString>
#include <QVector>
#include "HardwareModel.h"

QString generateHardwareCode(const QVector<HardwareOp>& ops, int hbmCols, int ubCols, int cellBytes);