#!/bin/bash
set -u
cd /workspace/ascendc_probe
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
SRC=probe_kernel-cce-hiipu64-hisilicon-cce-dav-c220-vec.ccei
for V in 1 2 3; do
  echo "=== ISEL VARIANT $V ==="
  case $V in
    1) OPT=( -mllvm --print-after-isel );;
    2) OPT=( -mllvm --print-after-all );;
    3) OPT=( -mllvm --print-after-isel -mllvm --print-machine-bfi );;
  esac
  $B -cc1 -triple hiipu64-hisilicon-cce -x cce -O3 -emit-obj "${OPT[@]}" "$SRC" -o isel_v$V.o > isel_v$V.out 2> isel_v$V.err
  echo EXIT=$?; wc -c isel_v$V.out isel_v$V.err
  head -10 isel_v$V.err
  grep -n -i -E 'probe|MBB|MachineBasicBlock|VADD|DataCopy|MTE|PIPE|MCInst|BB#' isel_v$V.err | head -20
done