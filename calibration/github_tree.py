import requests,sys,json
sys.stdout.reconfigure(encoding='utf-8')
repo=sys.argv[1]
r=requests.get(f'https://api.github.com/repos/{repo}',headers={'User-Agent':'research-bot'},timeout=30).json()
branch=r.get('default_branch'); print('DEFAULT',branch)
t=requests.get(f'https://api.github.com/repos/{repo}/git/trees/{branch}',params={'recursive':'1'},headers={'User-Agent':'research-bot'},timeout=30).json()
print('TREE',len(t.get('tree',[])))
for it in t.get('tree',[]):
 p=it['path']
 if any(k in p for k in ['Integration','VecAdd','HIVM','docs','README']):
  print(it['type'],p)
