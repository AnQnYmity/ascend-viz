#!/bin/bash
set -u
cd /workspace/ascendc_probe
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
for O in -print-after-isel -print-machine-bfi -print-machine-cycles -print-after-auto-sync -print-after=isel -print-after=instruction-select -print-after=machine-scheduler; do
  echo "=== $O ==="
  $B -cc1 -triple hiipu64-hisilicon-cce -fcce-is-aicore -O2 -emit-obj -mllvm "$O" tiny.cpp -o opt_cce.o > opt_cce.out 2> opt_cce.err
  echo EXIT=$?; head -6 opt_cce.err
done