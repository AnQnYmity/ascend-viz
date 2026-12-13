import requests, sys, json, time
queries=sys.argv[1:] or ['bisheng compiler','ascendc','hiipu64','ccec ascend','msprof ascend','hivm mlir']
h={'Accept':'application/vnd.github+json','User-Agent':'research-bot'}
for q in queries:
 print('\n=== GITHUB REPOS:',q,'===')
 r=requests.get('https://api.github.com/search/repositories',params={'q':q,'per_page':8,'sort':'stars','order':'desc'},headers=h,timeout=30)
 print('STATUS',r.status_code)
 if r.status_code!=200:
  print(r.text[:300]); continue
 data=r.json()
 print('TOTAL',data.get('total_count'))
 for it in data.get('items',[])[:8]:
  print(f"{it['full_name']} | stars={it['stargazers_count']} | {it.get('description')} | {it['html_url']}")
 time.sleep(2)
