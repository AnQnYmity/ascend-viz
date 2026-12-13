import requests, sys
from lxml import html
q=' '.join(sys.argv[1:])
r=requests.get('https://www.bing.com/search',params={'q':q,'setmkt':'en-US','setlang':'en-US','cc':'US'},headers={'User-Agent':'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/120 Safari/537.36','Accept-Language':'en-US,en;q=0.9'},timeout=30)
print('STATUS',r.status_code,'LEN',len(r.text),'URL',r.url)
t=html.fromstring(r.text)
rows=t.xpath("//li[contains(@class,'b_algo')]")
print('ROWS',len(rows))
for row in rows[:10]:
 a=row.xpath('.//h2/a')
 if a:
  print('TITLE:',' '.join(a[0].text_content().split()))
  print('URL:',a[0].get('href'))
  p=row.xpath('.//p')
  if p: print('SNIP:',' '.join(p[0].text_content().split())[:300])
