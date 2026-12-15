#pragma once
#include <QString>

struct CellRef {
    QString grid;
    int row = -1;
    int col = -1;
    bool isValid() const { return !grid.isEmpty() && row >= 0 && col >= 0; }
};

struct MemoryPlacement {
    QString name;
    qint64 startByte = 0;
    qint64 sizeBytes = 0;
};

struct HardwareOp {
    QString id;
    QString type; // MTE2, MTE3, Add, Muls
    CellRef src1;
    CellRef src2;
    CellRef dst;
    double scalar = 1.0;
};

struct DataBlock {
    QString name;
    QString dtype = "float";
    int bytes = 1024;
    int rows = 16;
    int cols = 16;
    QString layout = "ND";
    QString shape = "1,1,1,1";
};