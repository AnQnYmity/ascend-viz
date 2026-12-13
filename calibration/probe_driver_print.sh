#!/bin/bash
set -u
cd /workspace/ascendc_probe
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/ccec
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw)
BASE=(-c --cce-aicore-lang --cce-aicore-arch=dav-c220-vec --cce-aicore-only -O3 -std=c++17 "${INC[@]}" -DTILING_KEY_VAR=0)
for V in 1 2 3; do
  echo "=== DRIVER PRINT $V ==="
  case $V in
    1) EXTRA=(-mllvm --print-after-isel);;
    2) EXTRA=(-Xclang -mllvm -Xclang --print-after-isel);;
    3) EXTRA=(-Xclang -mllvm -Xclang --print-after-all);;
  esac
  $B "${BASE[@]}" "${EXTRA[@]}" probe_kernel.cpp -o dprint_v$V.o > dprint_v$V.out 2> dprint_v$V.err
  echo EXIT=$?; wc -c dprint_v$V.out dprint_v$V.err; head -8 dprint_v$V.err
  grep -n -i -E 'probe|MBB|MachineBasicBlock|VADD|DataCopy|MTE|PIPE|MCInst|bb\\.' dprint_v$V.err | head -15
done