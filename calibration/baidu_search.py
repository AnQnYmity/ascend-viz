import requests,sys
from lxml import html
q=' '.join(sys.argv[1:])
r=requests.get('https://www.baidu.com/s',params={'wd':q},headers={'User-Agent':'Mozilla/5.0'},timeout=30)
print('STATUS',r.status_code,'LEN',len(r.text))
t=html.fromstring(r.text)
for h in t.xpath("//h3"):
 a=h.xpath('.//a')
 if a:
  print('TITLE:',' '.join(a[0].text_content().split()))
  print('URL:',a[0].get('href'))
