#!/bin/bash
set -u
cd /workspace/ascendc_probe
export PATH=/usr/local/Ascend/cann-9.1.0/bin:$PATH
rm -rf hivm_temps3
bishengir-compile add_hivm.mlir --enable-hivm-compile --target=Ascend910B3 --save-temps=hivm_temps3 -o add_hivm3.o > hivm3.out 2> hivm3.err
echo EXIT=$?
head -30 hivm3.err
ls -l add_hivm3.o 2>/dev/null
find hivm_temps3 -maxdepth 2 -type f 2>/dev/null | head -20