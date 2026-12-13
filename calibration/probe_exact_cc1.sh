#!/bin/bash
set -u
cd /workspace/ascendc_probe/env_dump
LINE=$(sed -n '3p' cc1cmd.txt)
echo "LEN=${#LINE}"
eval "$LINE -mllvm -print-after-isel" > exact.out 2> exact.err
echo EXIT=$?
wc -c exact.out exact.err
head -20 exact.err
grep -n -i -E 'probe|MachineBasicBlock|VADD|DataCopy|MTE|PIPE|MCInst|bb\\.' exact.err | head -30