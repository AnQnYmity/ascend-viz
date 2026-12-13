import requests, sys
q=' '.join(sys.argv[1:])
r=requests.get('https://api.crossref.org/works',params={'query.bibliographic':q,'rows':8},timeout=30,headers={'User-Agent':'research-bot (mailto:test@example.com)'})
print('QUERY:',q,'STATUS',r.status_code)
if r.status_code!=200: print(r.text[:300]); raise SystemExit
for it in r.json().get('message',{}).get('items',[]):
 print('\nTITLE:', ' '.join(it.get('title',[])))
 print('YEAR:', it.get('published',{}).get('date-parts',[['?']])[0][0], 'TYPE:',it.get('type'))
 print('DOI:',it.get('DOI'),'URL:',it.get('URL'))
 print('CONTAINER:', ' '.join(it.get('container-title',[])))
