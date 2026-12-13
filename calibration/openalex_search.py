import requests, sys
q=' '.join(sys.argv[1:])
r=requests.get('https://api.openalex.org/works',params={'search':q,'per-page':10},timeout=30,headers={'User-Agent':'research-bot'})
print('QUERY:',q,'STATUS',r.status_code)
if r.status_code!=200: print(r.text[:300]); raise SystemExit
for it in r.json().get('results',[]):
 print('\nTITLE:',it.get('title'))
 print('YEAR:',it.get('publication_year'),'CITES:',it.get('cited_by_count'))
 print('DOI:',it.get('doi'),'URL:',it.get('id'))
 print('HOST:',(it.get('primary_location') or {}).get('source',{}) if it.get('primary_location') else None)
