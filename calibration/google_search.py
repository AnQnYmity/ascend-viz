import requests, sys
from lxml import html
q=' '.join(sys.argv[1:])
r=requests.get('https://www.google.com/search',params={'q':q,'num':10,'hl':'en','gbv':'1'},headers={'User-Agent':'Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 Chrome/120 Safari/537.36'},timeout=30)
print('STATUS',r.status_code,'LEN',len(r.text))
t=html.fromstring(r.text)
for xp in ["//h3","//a[contains(@href,'http')]"]:
 rows=t.xpath(xp)
 print('XP',xp,'COUNT',len(rows))
 for row in rows[:15]:
  print(row.tag, ' '.join(row.text_content().split())[:120], row.get('href'))
