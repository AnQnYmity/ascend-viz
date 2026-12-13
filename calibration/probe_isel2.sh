#!/bin/bash
set -u
cd /workspace/ascendc_probe
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
SRC=probe_kernel-cce-hiipu64-hisilicon-cce-dav-c220-vec.ccei
for X in c++-cpp-output cpp-output c++-header; do
  echo "=== LANG $X ==="
  $B -cc1 -triple hiipu64-hisilicon-cce -x $X -O3 -emit-obj -mllvm --print-after-isel "$SRC" -o isel2_$X.o > isel2_$X.out 2> isel2_$X.err
  echo EXIT=$?; wc -c isel2_$X.out isel2_$X.err
  head -12 isel2_$X.err
  grep -n -i -E 'probe|MBB|MachineBasicBlock|VADD|DataCopy|MTE|PIPE|MCInst|BB#' isel2_$X.err | head -12
done