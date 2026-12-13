import requests,sys
sys.stdout.reconfigure(encoding='utf-8')
repo=sys.argv[1]; path=sys.argv[2]
r=requests.get(f'https://api.github.com/repos/{repo}/contents/{path}',headers={'User-Agent':'research-bot'},timeout=30)
print('STATUS',r.status_code)
for it in r.json() if isinstance(r.json(),list) else []:
 print(it['type'],it['name'],it.get('download_url'))
