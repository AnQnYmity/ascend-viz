import requests, sys, json
for repo in sys.argv[1:]:
 print('\n===',repo,'===')
 r=requests.get(f'https://api.github.com/repos/{repo}',headers={'Accept':'application/vnd.github+json','User-Agent':'research-bot'},timeout=30)
 print('STATUS',r.status_code)
 if r.status_code!=200: print(r.text[:200]); continue
 d=r.json()
 print('DESC',d.get('description'))
 print('STARS',d.get('stargazers_count'),'UPDATED',d.get('updated_at'),'URL',d.get('html_url'))
 print('TOPICS',d.get('topics'))
 rr=requests.get(f'https://api.github.com/repos/{repo}/readme',headers={'Accept':'application/vnd.github.raw','User-Agent':'research-bot'},timeout=30)
 print('README STATUS',rr.status_code,'LEN',len(rr.text))
 print(rr.text[:3000])
