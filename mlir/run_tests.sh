#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

MLIR_OPT="${MLIR_OPT:-/usr/lib/llvm-21/bin/mlir-opt}"
BIN="build/ascendc-mlir-opt"
OUT="${TMPDIR:-/tmp}/ascendc-mlir-test"
rm -rf "$OUT"
mkdir -p "$OUT"

"$MLIR_OPT" examples/vector_add.mlir --verify-diagnostics -o /dev/null
"$MLIR_OPT" examples/vector_add_pipeline.mlir --verify-diagnostics -o /dev/null

"$BIN" examples/vector_add.mlir --n=130000 --cost="$OUT/serial.json" --code="$OUT/serial.cpp"
"$BIN" examples/vector_add_pipeline.mlir --n=130000 --cost="$OUT/pipeline.json" --code="$OUT/pipeline.cpp"

python3 - "$OUT" <<'PY'
import json
import sys
from pathlib import Path

out = Path(sys.argv[1])
serial = json.loads((out / "serial.json").read_text())
pipeline = json.loads((out / "pipeline.json").read_text())
assert serial["mode"] == "serial", serial
assert pipeline["mode"] == "pipeline", pipeline
assert serial["estimated_ns"] > 0, serial
assert pipeline["estimated_ns"] > 0, pipeline
assert pipeline["estimated_ns"] < serial["estimated_ns"], (serial, pipeline)
assert "PipeBarrier" in (out / "serial.cpp").read_text()
code = (out / "pipeline.cpp").read_text()
assert "TQue<QuePosition::VECIN, 2>" in code, code
assert ".EnQue(" in code and ".DeQue<" in code, code
assert "((t0 + 1) * 4096)" in code, code
print("cost serial_us=%.3f pipeline_us=%.3f" % (serial["estimated_us"], pipeline["estimated_us"]))
print("checks passed")
PY

echo "outputs: $OUT"