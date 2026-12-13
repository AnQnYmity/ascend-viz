from pathlib import Path
import shlex, subprocess
base=Path('/workspace/ascendc_probe/env_dump')
line=base.joinpath('cc1cmd.txt').read_text().splitlines()[2]
args=shlex.split(line)
for name,pos in [('after_cc1',2),('before_fcce',args.index('-fcce-is-aicore')),('end',len(args))]:
    a=args[:pos]+['-mllvm','-print-after-isel']+args[pos:]
    p=subprocess.run(a,cwd=base,text=True,capture_output=True)
    print('===',name,'EXIT',p.returncode,'===')
    print((p.stderr or '')[:800])