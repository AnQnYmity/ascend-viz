import requests, sys
from lxml import etree
q=' '.join(sys.argv[1:])
r=requests.get('http://export.arxiv.org/api/query',params={'search_query':f'all:"{q}"','start':0,'max_results':8},timeout=30,headers={'User-Agent':'research-bot'})
print('QUERY',q,'STATUS',r.status_code,'LEN',len(r.text))
root=etree.fromstring(r.content)
ns={'a':'http://www.w3.org/2005/Atom'}
for e in root.xpath('//a:entry',namespaces=ns):
 print('\nTITLE:',' '.join(e.xpath('./a:title/text()',namespaces=ns)).strip())
 print('ID:',e.xpath('./a:id/text()',namespaces=ns)[0])
 print('PUB:',e.xpath('./a:published/text()',namespaces=ns)[0])
 print('SUM:',' '.join(e.xpath('./a:summary/text()',namespaces=ns)).strip()[:500])
