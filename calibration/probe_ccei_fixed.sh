#!/bin/bash
set -u
cd /workspace/ascendc_probe
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
SRC=probe_kernel-cce-hiipu64-hisilicon-cce-dav-c220-vec.ccei
sed -e 's/\[aicore, host\]/__attribute__((cce_aicore))/g' -e 's/\[aicore\]/__attribute__((cce_aicore))/g' -e 's/\[host\]//g' "$SRC" > ccei_fixed.cpp
for V in 1 2; do
  echo "=== FIXED CCEI $V ==="
  case $V in
    1) EXTRA=(-fcce-enable-asc-lang -mllvm -print-after-isel);;
    2) EXTRA=(-fcce-enable-asc-lang);;
  esac
  $B -cc1 -triple hiipu64-hisilicon-cce -x c++-cpp-output -O3 -emit-obj -D__CLANG_CCE_RUNTIME_WRAPPER_H__=1 -D__CLANG_CCE_TYPES_H__=1 -D__CCE_BUILTIN_VARS_H=1 -D__CCE_TYPES_H__=1 "${EXTRA[@]}" ccei_fixed.cpp -o ccei_fixed_$V.o > ccei_fixed_$V.out 2> ccei_fixed_$V.err
  echo EXIT=$?; wc -c ccei_fixed_$V.out ccei_fixed_$V.err; head -10 ccei_fixed_$V.err
  grep -n -i -E 'probe|MachineBasicBlock|VADD|DataCopy|MTE|PIPE|MCInst|bb\\.' ccei_fixed_$V.err | head -20
done