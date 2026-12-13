#!/bin/bash
set -u
cd /workspace/ascendc_probe
export PATH=/usr/local/Ascend/cann-9.1.0/bin:$PATH
rm -rf hivm_asm_temps hivm_asm.o ha.out ha.err
bishengir-compile add_hivm.mlir \
  --enable-hivm-compile \
  --target=Ascend910B3 \
  --hivmc-args='--print-after-isel' \
  --save-temps=hivm_asm_temps \
  -o hivm_asm.o > ha.out 2> ha.err
echo EXIT=$?
wc -c ha.out ha.err
grep -n -i -E 'After Instruction Selection|Machine code|bb\.|IMOV|ADDi|MOVEMASK|SET_FLAG|WAIT_FLAG' ha.err | head -60
head -30 ha.err