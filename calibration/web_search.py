import sys, requests
from lxml import html
q=' '.join(sys.argv[1:])
headers={'User-Agent':'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/120 Safari/537.36'}
for engine,url,params in [
 ('bing','https://www.bing.com/search',{'q':q,'cc':'us','setlang':'en'}),
 ('google','https://www.google.com/search',{'q':q,'num':'10','hl':'en'}),
]:
 r=requests.get(url,params=params,timeout=25,headers=headers)
 print('ENGINE:',engine,'STATUS:',r.status_code,'LEN:',len(r.text))
 t=html.fromstring(r.text)
 if engine=='bing':
  rows=t.xpath("//li[contains(@class,'b_algo')]")
  print('RESULTS:',len(rows))
  for row in rows[:10]:
   a=row.xpath(".//h2/a")
   if a:
    print('TITLE:',' '.join(a[0].text_content().split()))
    print('URL:',a[0].get('href'))
    sn=row.xpath(".//p")
    if sn: print('SNIP:',' '.join(sn[0].text_content().split())[:300])
 else:
  rows=t.xpath("//div[contains(@class,'yuRUbf')]")
  print('RESULTS:',len(rows))
  for row in rows[:10]:
   a=row.xpath(".//a")
   if a:
    print('TITLE:',' '.join(a[0].text_content().split()))
    print('URL:',a[0].get('href'))
