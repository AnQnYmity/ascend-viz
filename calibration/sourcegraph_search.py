import requests, sys, json
queries=sys.argv[1:] or ['hiipu64','cce-aicore','bishengir','print-after-isel']
for q in queries:
 print('\n=== SOURCEGRAPH:',q,'===')
 url='https://sourcegraph.com/.api/search/stream'
 try:
  r=requests.get(url,params={'q':f'context:global {q} count:20','v':'V3'},headers={'User-Agent':'research-bot'},timeout=60,stream=True)
  print('STATUS',r.status_code)
  event=None
  for line in r.iter_lines(decode_unicode=True):
   if not line: continue
   if line.startswith('event: '): event=line[7:]
   elif line.startswith('data: ') and event=='matches':
    try:
     data=json.loads(line[6:])
     for m in data:
      repo=m.get('repository','')
      path=m.get('path','')
      print(f'{repo} :: {path}')
      for lm in m.get('lineMatches',[])[:2]:
       print('  ',lm.get('line','')[:220])
    except Exception as e: print('PARSE',e)
 except Exception as e:
  print('ERR',e)
