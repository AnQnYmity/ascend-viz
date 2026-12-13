#!/bin/bash
set -u
cd /workspace/ascendc_probe
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
for F in '' '-fcce-is-aicore' '-fcce-enable-asc-lang'; do
  for O in -print-after-isel -print-machine-bfi -print-after-all; do
    echo "=== FLAG [$F] OPT [$O] ==="
    $B -cc1 -triple hiipu64-hisilicon-cce $F -O2 -emit-obj -mllvm "$O" tiny.cpp -o opt_t.o > opt_t.out 2> opt_t.err
    echo EXIT=$?; head -4 opt_t.err
  done
done