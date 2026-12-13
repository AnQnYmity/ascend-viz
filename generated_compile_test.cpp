#include "kernel_operator.h"
using namespace AscendC;

constexpr uint32_t CELL_BYTES = 1024;
constexpr uint32_t CELL_FLOATS = CELL_BYTES / sizeof(float);
constexpr uint32_t HBM_COLS = 4;
constexpr uint32_t UB_COLS = 2;

__aicore__ inline uint32_t hbmOffset(uint32_t row, uint32_t col)
{
    return (row * HBM_COLS + col) * CELL_FLOATS;
}

__global__ __aicore__ void hardware_map_kernel(GM_ADDR hbm, uint32_t totalLength)
{
    GlobalTensor<float> hbmGm;
    hbmGm.SetGlobalBuffer((__gm__ float*)hbm, totalLength / sizeof(float));
    TPipe pipe;
    TBuf<QuePosition::VECCALC> buf_0_0;
    TBuf<QuePosition::VECCALC> buf_0_1;
    TBuf<QuePosition::VECCALC> buf_1_0;
    TBuf<QuePosition::VECCALC> buf_1_1;
    TBuf<QuePosition::VECCALC> buf_2_0;
    TBuf<QuePosition::VECCALC> buf_2_1;
    pipe.InitBuffer(buf_0_0, CELL_BYTES);
    pipe.InitBuffer(buf_0_1, CELL_BYTES);
    pipe.InitBuffer(buf_1_0, CELL_BYTES);
    pipe.InitBuffer(buf_1_1, CELL_BYTES);
    pipe.InitBuffer(buf_2_0, CELL_BYTES);
    pipe.InitBuffer(buf_2_1, CELL_BYTES);

    LocalTensor<float> ub_0_0 = buf_0_0.Get<float>();
    LocalTensor<float> ub_0_1 = buf_0_1.Get<float>();
    LocalTensor<float> ub_1_0 = buf_1_0.Get<float>();
    LocalTensor<float> ub_1_1 = buf_1_1.Get<float>();
    LocalTensor<float> ub_2_0 = buf_2_0.Get<float>();
    LocalTensor<float> ub_2_1 = buf_2_1.Get<float>();

    // op1: MTE2
    DataCopy(ub_0_0, hbmGm[hbmOffset(0, 0)], CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    // op2: MTE2
    DataCopy(ub_0_1, hbmGm[hbmOffset(0, 1)], CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    // op3: MTE2
    DataCopy(ub_1_0, hbmGm[hbmOffset(0, 2)], CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    // op4: MTE2
    DataCopy(ub_1_1, hbmGm[hbmOffset(0, 3)], CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    // op5: Add
    Add(ub_2_0, ub_0_0, ub_1_0, CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    // op6: Add
    Add(ub_2_1, ub_0_1, ub_1_1, CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    // op7: MTE3
    DataCopy(hbmGm[hbmOffset(1, 0)], ub_2_0, CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    // op8: MTE3
    DataCopy(hbmGm[hbmOffset(1, 1)], ub_2_1, CELL_FLOATS);
    PipeBarrier<PIPE_ALL>();

    SyncAll();
}