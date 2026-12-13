#!/bin/bash
set -euo pipefail
cd /workspace/ascendc_viz_calib
for n in 4096 16384 65536 262144 1048576; do
  bash run_bench.sh "$n" 30 0 2>&1 | grep '^RESULT' || echo "FAILED n=$n"
done