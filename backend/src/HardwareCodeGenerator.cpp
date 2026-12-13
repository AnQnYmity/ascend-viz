#include "HardwareCodeGenerator.h"
#include <QMap>
#include <QStringList>

namespace {
QString ubVar(const CellRef& ref) {
    return QString("ub_%1_%2").arg(ref.row).arg(ref.col);
}
}

QString generateHardwareCode(const QVector<HardwareOp>& ops, int hbmCols, int ubCols, int cellBytes) {
    QMap<QString, CellRef> ubCells;
    auto addUb = [&](const CellRef& ref) {
        if (ref.grid == "UB") ubCells.insert(QString("%1_%2").arg(ref.row).arg(ref.col), ref);
    };
    for (const auto& op : ops) {
        addUb(op.src1);
        addUb(op.src2);
        addUb(op.dst);
    }

    QStringList code;
    code << "#include \"kernel_operator.h\"";
    code << "using namespace AscendC;";
    code << "";
    code << QString("constexpr uint32_t CELL_BYTES = %1;").arg(cellBytes);
    code << "constexpr uint32_t CELL_FLOATS = CELL_BYTES / sizeof(float);";
    code << QString("constexpr uint32_t HBM_COLS = %1;").arg(hbmCols);
    code << QString("constexpr uint32_t UB_COLS = %1;").arg(ubCols);
    code << "";
    code << "__aicore__ inline uint32_t hbmOffset(uint32_t row, uint32_t col)";
    code << "{";
    code << "    return (row * HBM_COLS + col) * CELL_FLOATS;";
    code << "}";
    code << "";
    code << "__global__ __aicore__ void hardware_map_kernel(GM_ADDR hbm, uint32_t totalLength)";
    code << "{";
    code << "    GlobalTensor<float> hbmGm;";
    code << "    hbmGm.SetGlobalBuffer((__gm__ float*)hbm, totalLength / sizeof(float));";
    code << "    TPipe pipe;";
    for (auto it = ubCells.begin(); it != ubCells.end(); ++it) {
        code << QString("    TBuf<QuePosition::VECCALC> buf_%1;").arg(ubVar(it.value()).mid(3));
    }
    for (auto it = ubCells.begin(); it != ubCells.end(); ++it) {
        code << QString("    pipe.InitBuffer(buf_%1, CELL_BYTES);").arg(ubVar(it.value()).mid(3));
    }
    code << "";
    for (auto it = ubCells.begin(); it != ubCells.end(); ++it) {
        code << QString("    LocalTensor<float> %1 = buf_%2.Get<float>();").arg(ubVar(it.value()), ubVar(it.value()).mid(3));
    }
    code << "";
    auto needsBarrier = [](const QString& a, const QString& b) {
        if (a == "MTE2" && b == "Add") return true;
        if (a == "MTE2" && b == "Muls") return true;
        if ((a == "Add" || a == "Muls") && b == "MTE3") return true;
        if (a == "MTE3" && b == "MTE2") return true;
        return false;
    };
    for (int i = 0; i < ops.size(); ++i) {
        const auto& op = ops[i];
        code << QString("    // %1: %2").arg(op.id, op.type);
        if (op.type == "MTE2") {
            code << QString("    DataCopy(%1, hbmGm[hbmOffset(%2, %3)], CELL_FLOATS);")
                .arg(ubVar(op.dst)).arg(op.src1.row).arg(op.src1.col);
        } else if (op.type == "MTE3") {
            code << QString("    DataCopy(hbmGm[hbmOffset(%1, %2)], %3, CELL_FLOATS);")
                .arg(op.dst.row).arg(op.dst.col).arg(ubVar(op.src1));
        } else if (op.type == "Add") {
            code << QString("    Add(%1, %2, %3, CELL_FLOATS);")
                .arg(ubVar(op.dst), ubVar(op.src1), ubVar(op.src2));
        } else if (op.type == "Muls") {
            code << QString("    Muls(%1, %2, %3f, CELL_FLOATS);")
                .arg(ubVar(op.dst), ubVar(op.src1))
                .arg(QString::number(op.scalar, 'f', 2));
        }
        if (i + 1 < ops.size() && needsBarrier(op.type, ops[i + 1].type)) {
            code << "    PipeBarrier<PIPE_ALL>();";
        }
        code << "";
    }
    code << "    SyncAll();";
    code << "}";
    return code.join("\n");
}