#!/bin/bash
set -euo pipefail
cd /workspace/ascendc_viz_calib
PKG=/workspace/ascendc_viz_calib/VectorAdd/build_out/_CPack_Packages/Linux/External/custom_opp_openEuler_aarch64.run/packages/vendors/customize
CANN=/usr/local/Ascend/cann-9.2.2
export ASCEND_CUSTOM_OPP_PATH="$PKG${ASCEND_CUSTOM_OPP_PATH:+:$ASCEND_CUSTOM_OPP_PATH}"
export LD_LIBRARY_PATH="$PKG/op_api/lib:$CANN/lib64:${LD_LIBRARY_PATH:-}"
export ASCEND_HOME_PATH="$CANN"
./vector_add_bench "${1:-65536}" "${2:-20}" "${3:-0}"