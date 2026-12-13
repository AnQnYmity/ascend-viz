#!/bin/bash
set -u
cd /workspace/ascendc_probe
rm -rf jit_temps; mkdir jit_temps; cd jit_temps
cp ../probe_kernel.cpp .
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/ccec
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw)
$B --cce-aicore-jit --cce-aicore-lang --cce-aicore-arch=dav-c220-vec -c -save-temps -O3 -std=c++17 "${INC[@]}" -DTILING_KEY_VAR=0 probe_kernel.cpp -o probe.o > out.txt 2> err.txt
echo EXIT=$?; cat err.txt | head -20; ls -la