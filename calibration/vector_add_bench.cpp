#include <acl/acl.h>
#include "aclnn_vector_add.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(expr)                                                                 \
    do {                                                                            \
        aclError ret = (expr);                                                      \
        if (ret != ACL_SUCCESS) {                                                   \
            std::fprintf(stderr, "ACL error %d at %s:%d\n", (int)ret, __FILE__, __LINE__); \
            std::exit(2);                                                           \
        }                                                                           \
    } while (0)

int main(int argc, char** argv) {
    int64_t n = argc > 1 ? std::atoll(argv[1]) : 65536;
    int iters = argc > 2 ? std::atoi(argv[2]) : 20;
    int device = argc > 3 ? std::atoi(argv[3]) : 0;
    if (n <= 0 || iters <= 0) return 2;

    CHECK(aclInit(nullptr));
    CHECK(aclrtSetDevice(device));
    aclrtStream stream = nullptr;
    CHECK(aclrtCreateStream(&stream));

    const size_t bytes = (size_t)n * sizeof(float);
    std::vector<float> h1((size_t)n, 1.0f), h2((size_t)n, 2.0f), out((size_t)n, 0.0f);
    void *d1 = nullptr, *d2 = nullptr, *dy = nullptr;
    CHECK(aclrtMalloc(&d1, bytes, ACL_MEM_MALLOC_HUGE_FIRST));
    CHECK(aclrtMalloc(&d2, bytes, ACL_MEM_MALLOC_HUGE_FIRST));
    CHECK(aclrtMalloc(&dy, bytes, ACL_MEM_MALLOC_HUGE_FIRST));
    CHECK(aclrtMemcpy(d1, bytes, h1.data(), bytes, ACL_MEMCPY_HOST_TO_DEVICE));
    CHECK(aclrtMemcpy(d2, bytes, h2.data(), bytes, ACL_MEMCPY_HOST_TO_DEVICE));

    int64_t shape[1] = {n};
    int64_t strides[1] = {1};
    aclTensor* x1 = aclCreateTensor(shape, 1, ACL_FLOAT, strides, 0, ACL_FORMAT_ND, shape, 1, d1);
    aclTensor* x2 = aclCreateTensor(shape, 1, ACL_FLOAT, strides, 0, ACL_FORMAT_ND, shape, 1, d2);
    aclTensor* y = aclCreateTensor(shape, 1, ACL_FLOAT, strides, 0, ACL_FORMAT_ND, shape, 1, dy);
    if (!x1 || !x2 || !y) return 2;

    std::fprintf(stderr, "tensors x1=%p x2=%p y=%p n=%lld\n", (void*)x1, (void*)x2, (void*)y, (long long)n);
    uint64_t workspaceSize = 0;
    aclOpExecutor* executor = nullptr;
    aclnnStatus status = aclnnVectorAddGetWorkspaceSize(x1, x2, y, &workspaceSize, &executor);
    if (status != 0) {
        std::fprintf(stderr, "aclnnVectorAddGetWorkspaceSize failed: %d msg=%s\n", (int)status, aclGetRecentErrMsg());
        return 3;
    }
    void* workspace = nullptr;
    if (workspaceSize) CHECK(aclrtMalloc(&workspace, workspaceSize, ACL_MEM_MALLOC_HUGE_FIRST));

    for (int i = 0; i < 5; ++i) {
        CHECK(aclnnVectorAdd(workspace, workspaceSize, executor, stream));
    }
    CHECK(aclrtSynchronizeStream(stream));

    aclrtEvent start = nullptr;
    aclrtEvent end = nullptr;
    CHECK(aclrtCreateEvent(&start));
    CHECK(aclrtCreateEvent(&end));
    CHECK(aclrtRecordEvent(start, stream));
    for (int i = 0; i < iters; ++i) {
        CHECK(aclnnVectorAdd(workspace, workspaceSize, executor, stream));
    }
    CHECK(aclrtRecordEvent(end, stream));
    CHECK(aclrtSynchronizeEvent(end));
    float elapsedMs = 0.0f;
    CHECK(aclrtEventElapsedTime(&elapsedMs, start, end));

    CHECK(aclrtMemcpy(out.data(), bytes, dy, bytes, ACL_MEMCPY_DEVICE_TO_HOST));
    std::printf("RESULT n=%lld iters=%d total_us=%.3f avg_us=%.3f checksum=%.4f\n",
                (long long)n, iters, elapsedMs * 1000.0, elapsedMs * 1000.0 / iters,
                out.empty() ? 0.0 : out[0]);

    CHECK(aclrtDestroyEvent(start));
    CHECK(aclrtDestroyEvent(end));
    if (workspace) CHECK(aclrtFree(workspace));
    aclDestroyTensor(x1);
    aclDestroyTensor(x2);
    aclDestroyTensor(y);
    CHECK(aclrtFree(d1));
    CHECK(aclrtFree(d2));
    CHECK(aclrtFree(dy));
    CHECK(aclrtDestroyStream(stream));
    CHECK(aclrtResetDevice(device));
    CHECK(aclFinalize());
    return 0;
}