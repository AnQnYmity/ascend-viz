#!/bin/bash
set -u
cd /workspace/ascendc_probe
rm -rf asm_variants; mkdir asm_variants; cd asm_variants
cp ../probe_kernel.cpp .
A=/usr/local/Ascend/cann-9.1.0/aarch64-linux
B=/usr/local/Ascend/cann-9.1.0/bin/ccec
INC=(-I$A/asc/impl/adv_api -I$A/asc/impl/basic_api -I$A/asc/impl/c_api -I$A/asc/impl/basic_api/reg_compute -I$A/asc/impl/simt_api -I$A/asc/impl/utils -I$A/asc -I$A/asc/include -I$A/asc/include/adv_api -I$A/asc/include/basic_api -I$A/asc/include/aicpu_api -I$A/asc/include/c_api -I$A/asc/include/basic_api/reg_compute -I$A/asc/include/simt_api -I$A/asc/include/utils -I$A/tikcpp/tikcfw)
BASE=(--cce-aicore-lang --cce-aicore-arch=dav-c220-vec -O3 -std=c++17 "${INC[@]}" -DTILING_KEY_VAR=0)
run() {
  NAME=$1; shift
  echo "=== $NAME ==="
  $B "$@" "${BASE[@]}" probe_kernel.cpp -o "$NAME.o" >"$NAME.out" 2>"$NAME.err"
  echo EXIT=$?
  wc -c "$NAME.out" "$NAME.err" | tail -1
  head -3 "$NAME.err"
  ls -1 | grep -E "$NAME.*\.(s|o|bc|ll|ccei)$" | head
}
run v1 -S --cce-aicore-only
run v2 -S
run v3 -S -x cce --cce-aicore-only
run v4 -c --cce-aicore-only -save-temps -fno-integrated-as
run v5 -c --cce-aicore-only -save-temps -fno-integrated-objemitter
run v6 -c --cce-aicore-only -save-temps -fno-integrated-as -fno-integrated-objemitter
run v7 -c --cce-aicore-only -save-temps=obj
run v8 -c --cce-aicore-only -save-temps -fno-integrated-as -fno-integrated-objemitter -fverbose-asm
echo '=== all files ==='; ls -la