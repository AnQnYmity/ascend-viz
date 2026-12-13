import requests,sys
sys.stdout.reconfigure(encoding='utf-8')
repo=sys.argv[1]; needles=sys.argv[2:]
r=requests.get(f'https://api.github.com/repos/{repo}',headers={'User-Agent':'research-bot'},timeout=30).json(); b=r['default_branch']
t=requests.get(f'https://api.github.com/repos/{repo}/git/trees/{b}',params={'recursive':'1'},headers={'User-Agent':'research-bot'},timeout=30).json()
for it in t.get('tree',[]):
 if any(n.lower() in it['path'].lower() for n in needles): print(it['type'],it['path'])
