import requests, sys, json
queries=sys.argv[1:] or ['hiipu64','cce-aicore','bishengir','print-after-isel']
for q in queries:
 print('\n=== GREP.APP:',q,'===')
 try:
  r=requests.get('https://grep.app/api/search',params={'q':q},headers={'User-Agent':'research-bot'},timeout=30)
  print('STATUS',r.status_code)
  data=r.json()
  hits=data.get('hits',{}).get('hits',[])
  print('TOTAL',data.get('hits',{}).get('total'))
  for h in hits[:8]:
   print(h.get('repo'), h.get('path'))
   print((h.get('content',{}).get('snippet') or '')[:220].replace('\n',' '))
 except Exception as e:
  print('ERR',e)
