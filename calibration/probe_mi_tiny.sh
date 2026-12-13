#!/bin/bash
set -u
cd /workspace/ascendc_probe
printf 'extern "C" int foo(int x) { return x + 1; }\n' > tiny.cpp
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
for O in -print-after-isel -print-after-all; do
  echo "=== $O ==="
  $B -cc1 -triple hiipu64-hisilicon-cce -O2 -emit-obj -mllvm "$O" tiny.cpp -o tiny_$O.o > tiny_$O.out 2> tiny_$O.err
  echo EXIT=$?; wc -c tiny_$O.out tiny_$O.err; head -20 tiny_$O.err
  grep -n -i -E 'foo|MBB|MachineBasicBlock|ADD|MCInst|bb\\.' tiny_$O.err | head -20
done