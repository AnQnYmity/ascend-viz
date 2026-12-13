import requests, sys, json
q=' '.join(sys.argv[1:])
url='https://api.semanticscholar.org/graph/v1/paper/search'
r=requests.get(url,params={'query':q,'limit':10,'fields':'title,authors,year,abstract,url,externalIds,venue,citationCount'},timeout=30,headers={'User-Agent':'research-bot'})
print('QUERY:',q,'STATUS',r.status_code)
if r.status_code!=200: print(r.text[:500]); raise SystemExit
for p in r.json().get('data',[]):
 print('\nTITLE:',p.get('title'))
 print('YEAR:',p.get('year'),'VENUE:',p.get('venue'),'CITES:',p.get('citationCount'))
 print('URL:',p.get('url'))
 print('IDS:',p.get('externalIds'))
 print('ABS:',(p.get('abstract') or '')[:500])
