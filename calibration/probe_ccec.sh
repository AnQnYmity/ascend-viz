#!/bin/bash
set -u
cd /workspace/ascendc_probe
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/ccec
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw)
BASE=(--cce-aicore-lang --cce-aicore-arch=dav-c220-vec --cce-aicore-only -O3 -std=c++17 "${INC[@]}" -DTILING_KEY_VAR=0)
echo '=== ccec -S ==='
$B -S "${BASE[@]}" probe_kernel.cpp -o ccec_probe.s > ccec_s.out 2> ccec_s.err
echo EXIT=$?; wc -c ccec_s.out ccec_s.err; head -8 ccec_s.err; ls -l ccec_probe.s 2>/dev/null
echo '=== ccec -c save ==='
$B -c -save-temps "${BASE[@]}" probe_kernel.cpp -o ccec_probe.o > ccec_c.out 2> ccec_c.err
echo EXIT=$?; wc -c ccec_c.out ccec_c.err; head -8 ccec_c.err; ls -la | grep -E 'ccec_probe|\.s$' | head
echo '=== ccec -### ==='
$B -### -c "${BASE[@]}" probe_kernel.cpp -o ccec_probe.o 2>&1 | head -30