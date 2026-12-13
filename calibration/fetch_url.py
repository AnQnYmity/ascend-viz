import sys, requests
u=sys.argv[1]
r=requests.get(u,headers={'User-Agent':'research-bot'},timeout=30)
print('STATUS',r.status_code,'LEN',len(r.text))
print(r.text)
