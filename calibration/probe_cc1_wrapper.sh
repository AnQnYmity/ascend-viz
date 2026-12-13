#!/bin/bash
set -u
cd /workspace/ascendc_probe
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
C=/usr/local/Ascend/cann-9.1.0/tools/bisheng_compiler/lib/clang/15.0.5
DEF=(-D__CCE__=1 -D__CCE_AICORE__=220 -D__CCE_ARCH__=100 -D__CCE_IS_AICORE__=1 -D__CCE_NEED_ADDR_TRANS=1 '-D__aicore__=__attribute__((cce_aicore))' '-D__gm__=__attribute__((cce_global))')
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw -isystem $C/include -internal-isystem /usr/include/c++/11 -internal-isystem /usr/include/aarch64-linux-gnu/c++/11 -internal-isystem /usr/include/c++/11/backward -internal-isystem /usr/lib/gcc/aarch64-linux-gnu/11/include -internal-isystem /usr/local/include -internal-isystem /usr/include/aarch64-linux-gnu -internal-isystem /usr/include)
for V in 1 2; do
  echo "=== WRAPPER $V ==="
  case $V in
    1) EXTRA=(-include $C/include/__clang_cce_runtime_wrapper.h -mllvm -print-after-isel);;
    2) EXTRA=(-include $C/include/__clang_cce_runtime_wrapper.h);;
  esac
  $B -cc1 -triple hiipu64-hisilicon-cce -O3 -emit-obj "${INC[@]}" "${DEF[@]}" "${EXTRA[@]}" probe_kernel.cpp -o cc1w_$V.o > cc1w_$V.out 2> cc1w_$V.err
  echo EXIT=$?; wc -c cc1w_$V.out cc1w_$V.err; head -10 cc1w_$V.err
  grep -n -i -E 'probe|MBB|MachineBasicBlock|VADD|DataCopy|MTE|PIPE|MCInst|bb\\.' cc1w_$V.err | head -20
done