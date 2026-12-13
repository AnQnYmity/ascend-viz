import requests, sys
q=' '.join(sys.argv[1:])
r=requests.get('https://api.openalex.org/works',params={'search':q,'per-page':3},timeout=30,headers={'User-Agent':'research-bot'})
print('STATUS',r.status_code)
for it in r.json().get('results',[])[:3]:
 print('\nTITLE:',it.get('title'))
 print('YEAR:',it.get('publication_year'),'DOI:',it.get('doi'),'CITES:',it.get('cited_by_count'))
 inv=it.get('abstract_inverted_index') or {}
 pos={}
 for w,ps in inv.items():
  for p in ps: pos[p]=w
 print('ABSTRACT:',' '.join(pos[i] for i in sorted(pos))[:1200])
