#!/bin/bash
set -u
B=/usr/local/Ascend/cann-9.1.0/bin/bisheng
for O in -print-after-all -print-after-isel print-after-isel --print-after-isel=true --print-after-isel --print-after=isel; do
  echo "=== $O ==="
  $B -cc1 -triple hiipu64-hisilicon-cce -mllvm "$O" -fsyntax-only /dev/null 2>&1 | head -4
done