#!/bin/bash
set -u
cd /workspace/ascendc_probe
export PATH=/usr/local/Ascend/cann-9.1.0/bin:$PATH
rm -f direct_all.o direct_all.err direct_all.out
hivmc hivm_asm_temps/module.hivm.opt.mlir --print-after-all -o direct_all.o > direct_all.out 2> direct_all.err
echo EXIT=$?
wc -c direct_all.out direct_all.err
grep -n -i -E 'Machine code|After Instruction Selection|MBB|bb\.|IMOV|ADDi|MOVEMASK|SET_FLAG|WAIT_FLAG' direct_all.err | head -40
grep -n -i -E 'Machine code|After Instruction Selection|MBB|bb\.' direct_all.out | head -20