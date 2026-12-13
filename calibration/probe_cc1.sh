#!/bin/bash
set -u
cd /workspace/ascendc_probe
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
C=/usr/local/Ascend/cann-9.1.0/tools/bisheng_compiler/lib/clang/15.0.5
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw -isystem $C/include)
for V in 1 2 3; do
  echo "=== cc1 variant $V ==="
  case $V in
    1) EXTRA=(-emit-obj -mllvm -print-machineinstrs);;
    2) EXTRA=(-emit-llvm);;
    3) EXTRA=(-S);;
  esac
  $B -cc1 -triple hiipu64-hisilicon-cce -O3 -std=c++17 "${INC[@]}" -DTILING_KEY_VAR=0 "${EXTRA[@]}" probe_kernel.cpp -o cc1_v$V.out > cc1_v$V.stdout 2> cc1_v$V.err
  echo EXIT=$?; wc -c cc1_v$V.stdout cc1_v$V.err; head -8 cc1_v$V.err; ls -l cc1_v$V.out 2>/dev/null; head -5 cc1_v$V.out 2>/dev/null
done