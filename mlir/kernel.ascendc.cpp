#include "kernel_operator.h"
using namespace AscendC;

static inline uint32_t ceil_div_u32(uint32_t a, uint32_t b) { return (a + b - 1) / b; }
static inline uint32_t min_u32(uint32_t a, uint32_t b) { return a < b ? a : b; }
static inline uint32_t max_u32(uint32_t a, uint32_t b) { return a > b ? a : b; }

extern "C" __global__ __aicore__ void vector_add(GM_ADDR arg0, GM_ADDR arg1, GM_ADDR arg2, uint32_t n) {
    GlobalTensor<float> arg0Gm;
    arg0Gm.SetGlobalBuffer((__gm__ float*)arg0, n);
    GlobalTensor<float> arg1Gm;
    arg1Gm.SetGlobalBuffer((__gm__ float*)arg1, n);
    GlobalTensor<float> arg2Gm;
    arg2Gm.SetGlobalBuffer((__gm__ float*)arg2, n);
    TBuf<TPosition::VECCALC> ubBuf;
    LocalTensor<float> ub = ubBuf.Get<float>(12288);
    for (uint32_t t0 = 0; t0 < ceil_div_u32(n, 4096); t0 += 1) {
        if ((min_u32((n - (t0 * 4096)), 4096) < 4096)) {
            DataCopyPad(ub[0], arg0Gm[(t0 * 4096)], min_u32((n - (t0 * 4096)), 4096));
            PipeBarrier<PIPE_ALL>();
            DataCopyPad(ub[4096], arg1Gm[(t0 * 4096)], min_u32((n - (t0 * 4096)), 4096));
            PipeBarrier<PIPE_ALL>();
        } else {
            DataCopy(ub[0], arg0Gm[(t0 * 4096)], min_u32((n - (t0 * 4096)), 4096));
            PipeBarrier<PIPE_ALL>();
            DataCopy(ub[4096], arg1Gm[(t0 * 4096)], min_u32((n - (t0 * 4096)), 4096));
            PipeBarrier<PIPE_ALL>();
        }
        Add(ub[8192], ub[0], ub[4096], min_u32((n - (t0 * 4096)), 4096));
        PipeBarrier<PIPE_ALL>();
        DataCopy(arg2Gm[(t0 * 4096)], ub[8192], min_u32((n - (t0 * 4096)), 4096));
        PipeBarrier<PIPE_ALL>();
    }
    PipeBarrier<PIPE_ALL>();
}
