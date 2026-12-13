#!/bin/bash
set -u
cd /workspace/ascendc_probe
export PATH=/usr/local/Ascend/cann-9.1.0/bin:$PATH
rm -f direct.o direct.err direct.out
hivmc hivm_asm_temps/module.hivm.opt.mlir --print-after-isel -o direct.o > direct.out 2> direct.err
echo EXIT=$?
wc -c direct.out direct.err
grep -n -i -E 'After Instruction Selection|Machine code|bb\.|IMOV|ADDi|MOVEMASK|SET_FLAG|WAIT_FLAG|MBB' direct.err | head -40
head -30 direct.err