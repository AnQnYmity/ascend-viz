import requests, sys, re
sys.stdout.reconfigure(encoding='utf-8')
base='https://raw.githubusercontent.com/Ascend/AscendNPU-IR/master/'
files=[
 'bishengir/lib/Tools/hivmc/HIVMCConfig.cpp',
 'bishengir/lib/Tools/hivmc/A3/HIVMCMainA3.cpp',
 'bishengir/include/bishengir/Tools/hivmc/HIVMCConfig.h',
 'bishengir/include/bishengir/Tools/hivmc/Config.h',
 'bishengir/lib/Tools/hivmc/Utility.cpp',
 'bishengir/include/bishengir/Tools/hivmc/Utility.h',
]
for f in files:
 r=requests.get(base+f,timeout=30)
 print('\n===== ',f,' status',r.status_code,' =====')
 if r.status_code!=200: continue
 for i,line in enumerate(r.text.splitlines()):
  if re.search(r'extraLlvm|ExtraLlvm|debug-llvm|debugLLVM|debugLlvm|llc|LLVM|print-after|print|dump|BISHENG|hivmc-args|llvm-opts|llvm-op',line,re.I):
   print(f'{i+1}: {line.strip()[:180]}')
