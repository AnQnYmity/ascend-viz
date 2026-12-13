#!/bin/bash
set -euo pipefail
cd /workspace/ascendc_viz_calib
PKG=/workspace/ascendc_viz_calib/VectorAdd/build_out/_CPack_Packages/Linux/External/custom_opp_openEuler_aarch64.run/packages/vendors/customize
CANN=/usr/local/Ascend/cann-9.2.2
g++ -std=c++17 -O2 vector_add_bench.cpp \
  -I"$PKG/op_api/include" -I"$CANN/include" \
  -L"$PKG/op_api/lib" -lcust_opapi \
  -L"$CANN/lib64" -lascendcl -lnnopbase \
  -Wl,-rpath,"$PKG/op_api/lib" -Wl,-rpath,"$CANN/lib64" \
  -o vector_add_bench
ls -lh vector_add_bench