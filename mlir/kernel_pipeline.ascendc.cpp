#include "kernel_operator.h"
using namespace AscendC;

static inline uint32_t ceil_div_u32(uint32_t a, uint32_t b) { return (a + b - 1) / b; }
static inline uint32_t min_u32(uint32_t a, uint32_t b) { return a < b ? a : b; }
static inline uint32_t max_u32(uint32_t a, uint32_t b) { return a > b ? a : b; }

extern "C" __global__ __aicore__ void vector_add_pipeline(GM_ADDR arg0, GM_ADDR arg1, GM_ADDR arg2, uint32_t n) {
    GlobalTensor<float> arg0Gm;
    arg0Gm.SetGlobalBuffer((__gm__ float*)arg0, n);
    GlobalTensor<float> arg1Gm;
    arg1Gm.SetGlobalBuffer((__gm__ float*)arg1, n);
    GlobalTensor<float> arg2Gm;
    arg2Gm.SetGlobalBuffer((__gm__ float*)arg2, n);
    TQue<QuePosition::VECIN, 2> q0;
    TQue<QuePosition::VECIN, 2> q1;
    TQue<QuePosition::VECOUT, 2> q2;
    LocalTensor<float> ub0;
    LocalTensor<float> ub1;
    LocalTensor<float> ub2;
    for (uint32_t t0 = 0; t0 < ceil_div_u32(n, 4096); t0 += 1) {
        ub0 = q0.AllocTensor<float>();
        DataCopy(ub0, arg0Gm[(t0 * 4096)], min_u32((n - (t0 * 4096)), 4096));
        q0.EnQue(ub0);
        ub1 = q1.AllocTensor<float>();
        DataCopy(ub1, arg1Gm[(t0 * 4096)], min_u32((n - (t0 * 4096)), 4096));
        q1.EnQue(ub1);
        ub0 = q0.DeQue<float>();
        ub1 = q1.DeQue<float>();
        ub2 = q2.AllocTensor<float>();
        Add(ub2, ub0, ub1, min_u32((n - (t0 * 4096)), 4096));
        q0.FreeTensor(ub0);
        q1.FreeTensor(ub1);
        q2.EnQue(ub2);
        ub2 = q2.DeQue<float>();
        DataCopy(arg2Gm[(t0 * 4096)], ub2, min_u32((n - (t0 * 4096)), 4096));
        q2.FreeTensor(ub2);
    }
    SyncAll();
}
