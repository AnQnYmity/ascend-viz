import requests, sys
from lxml import html
q=' '.join(sys.argv[1:])
r=requests.get('https://search.brave.com/search',params={'q':q,'source':'web'},headers={'User-Agent':'Mozilla/5.0'},timeout=30)
print('STATUS',r.status_code,'LEN',len(r.text))
t=html.fromstring(r.text)
# print candidate result blocks
for xp in ["//div[contains(@class,'snippet')]","//div[contains(@class,'result')]","//a[contains(@href,'http')]"]:
 rows=t.xpath(xp)
 print('XP',xp,'COUNT',len(rows))
 for row in rows[:10]:
  if row.tag=='a':
   print('A', ' '.join(row.text_content().split())[:100], row.get('href'))
  else:
   a=row.xpath('.//a[contains(@href,"http")]')
   if a: print('T', ' '.join(a[0].text_content().split())[:150], a[0].get('href'))
