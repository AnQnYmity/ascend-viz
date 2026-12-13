from pathlib import Path
import shlex, subprocess
base=Path('/workspace/ascendc_probe/env_dump')
args=shlex.split(base.joinpath('cc1cmd.txt').read_text().splitlines()[2])
variants=[
 ('double','-mllvm','--print-after-isel'),
 ('eq','-mllvm=--print-after-isel',None),
 ('dash_after','-mllvm','-print-after-isel'),
 ('double_eq','-mllvm','--print-after-isel=true'),
]
for name,x,y in variants:
    extra=[x] if y is None else [x,y]
    a=args[:2]+extra+args[2:]
    p=subprocess.run(a,cwd=base,text=True,capture_output=True)
    print('===',name,'EXIT',p.returncode,'===')
    print((p.stderr or '')[:500])