#!/bin/bash
set -u
cd /workspace/ascendc_probe
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
C=/usr/local/Ascend/cann-9.1.0/tools/bisheng_compiler/lib/clang/15.0.5
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw -isystem $C/include -internal-isystem /usr/include/c++/11 -internal-isystem /usr/include/aarch64-linux-gnu/c++/11 -internal-isystem /usr/include/c++/11/backward -internal-isystem /usr/lib/gcc/aarch64-linux-gnu/11/include -internal-isystem /usr/local/include -internal-isystem /usr/include/aarch64-linux-gnu -internal-isystem /usr/include)
for V in 1 2; do
  echo "=== CC1 STD VARIANT $V ==="
  case $V in
    1) EXTRA=(-mllvm --print-after-isel);;
    2) EXTRA=(-mllvm --print-after-all);;
  esac
  $B -cc1 -triple hiipu64-hisilicon-cce -O3 -emit-obj "${INC[@]}" -DTILING_KEY_VAR=0 "${EXTRA[@]}" probe_kernel.cpp -o cc1std_v$V.o > cc1std_v$V.out 2> cc1std_v$V.err
  echo EXIT=$?; wc -c cc1std_v$V.out cc1std_v$V.err; head -10 cc1std_v$V.err
  grep -n -i -E 'probe|MBB|MachineBasicBlock|VADD|DataCopy|MTE|PIPE|MCInst|bb\\.' cc1std_v$V.err | head -20
done