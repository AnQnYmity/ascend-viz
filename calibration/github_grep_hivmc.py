import requests, sys, re
sys.stdout.reconfigure(encoding='utf-8')
base='https://raw.githubusercontent.com/Ascend/AscendNPU-IR/master/'
files=[
 'bishengir/include/bishengir/Tools/hivmc/HIVMC.h',
 'bishengir/lib/Tools/hivmc/HIVMCMain.cpp',
 'bishengir/lib/Tools/hivmc/HIVMCConfig.cpp',
 'bishengir/lib/Tools/hivmc/BishengLlcBridge.cpp',
 'bishengir/lib/Tools/hivmc/A3/PassPipelineA3.cpp',
 'bishengir/lib/Tools/hivmc/A3/HIVMCMainA3.cpp',
 'bishengir/lib/Tools/hivmc/Utility.cpp',
]
for f in files:
 r=requests.get(base+f,timeout=30)
 print('\n===== ',f,' status',r.status_code,' =====')
 if r.status_code!=200: continue
 lines=r.text.splitlines()
 for i,line in enumerate(lines):
  if re.search(r'print-after|print|llc|LLVM|emit|assembly|machine|translate|object|binary|output',line,re.I):
   print(f'{i+1}: {line.strip()[:180]}')
