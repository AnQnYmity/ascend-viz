#include "kernel_operator.h"
#include "vector_add_tiling.h"

using namespace AscendC;

namespace {
constexpr uint32_t kTileElems = 4096;
}

extern "C" __global__ __aicore__ void vector_add(
    GM_ADDR x1, GM_ADDR x2, GM_ADDR y, GM_ADDR workspace, GM_ADDR tiling)
{
    REGISTER_TILING_DEFAULT(VectorAddTilingData);
    GET_TILING_DATA(tilingData, tiling);
    (void)workspace;

    const uint32_t n = tilingData.size;
    if (n == 0) return;

    GlobalTensor<float> x1Gm;
    GlobalTensor<float> x2Gm;
    GlobalTensor<float> yGm;
    x1Gm.SetGlobalBuffer((__gm__ float*)x1, n);
    x2Gm.SetGlobalBuffer((__gm__ float*)x2, n);
    yGm.SetGlobalBuffer((__gm__ float*)y, n);

    const uint32_t tileCount = (n + kTileElems - 1) / kTileElems;
    const uint32_t blockIdx = GetBlockIdx();
    const uint32_t blockNum = GetBlockNum();

    TQue<QuePosition::VECIN, 1> inQueueA;
    TQue<QuePosition::VECIN, 1> inQueueB;
    TQue<QuePosition::VECOUT, 1> outQueue;
    TPipe pipe;
    pipe.InitBuffer(inQueueA, 1, kTileElems * sizeof(float));
    pipe.InitBuffer(inQueueB, 1, kTileElems * sizeof(float));
    pipe.InitBuffer(outQueue, 1, kTileElems * sizeof(float));

    for (uint32_t tile = blockIdx; tile < tileCount; tile += blockNum) {
        const uint32_t begin = tile * kTileElems;
        const uint32_t remain = n - begin;
        const uint32_t count = remain < kTileElems ? remain : kTileElems;

        LocalTensor<float> a = inQueueA.AllocTensor<float>();
        LocalTensor<float> b = inQueueB.AllocTensor<float>();
        DataCopy(a, x1Gm[begin], count);
        DataCopy(b, x2Gm[begin], count);
        inQueueA.EnQue(a);
        inQueueB.EnQue(b);

        a = inQueueA.DeQue<float>();
        b = inQueueB.DeQue<float>();
        LocalTensor<float> c = outQueue.AllocTensor<float>();
        Add(c, a, b, count);
        outQueue.EnQue(c);

        inQueueA.FreeTensor(a);
        inQueueB.FreeTensor(b);
        c = outQueue.DeQue<float>();
        DataCopy(yGm[begin], c, count);
        outQueue.FreeTensor(c);
    }
}