#!/bin/bash
set -u
cd /workspace/ascendc_probe
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw)
$B -emit-llvm -S --cce-aicore-lang --cce-aicore-arch=dav-c220-vec --cce-aicore-only -O3 -std=c++17 "${INC[@]}" -DTILING_KEY_VAR=0 probe_kernel.cpp -o probe_kernel.ll 2>llvm.err
echo EXIT=$?
cat llvm.err | head -30
ls -l probe_kernel.ll 2>/dev/null
head -30 probe_kernel.ll 2>/dev/null