#!/bin/bash
set -u
cd /workspace/ascendc_probe
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/ccec
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw)
for V in 1 2 3; do
  echo "=== JIT $V ==="
  case $V in
    1) EXTRA=(--cce-aicore-jit -c);;
    2) EXTRA=(--cce-aicore-jit --cce-aicore-lang --cce-aicore-arch=dav-c220-vec -c);;
    3) EXTRA=(--cce-aicore-jit --cce-aicore-lang --cce-aicore-arch=dav-c220-vec -S);;
  esac
  $B "${EXTRA[@]}" -O3 -std=c++17 "${INC[@]}" -DTILING_KEY_VAR=0 probe_kernel.cpp -o jit_v$V.out > jit_v$V.stdout 2> jit_v$V.err
  echo EXIT=$?; wc -c jit_v$V.stdout jit_v$V.err; head -10 jit_v$V.err; ls -l jit_v$V.out 2>/dev/null; file jit_v$V.out 2>/dev/null || true
done