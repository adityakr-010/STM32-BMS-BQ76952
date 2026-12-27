"""Run from firmware root. NPZ cache, phase-10 summary, and pilot split are prerequisites."""
import sys
from pathlib import Path
import pandas as pd, numpy as np
base=Path(sys.argv[1])
cache=Path('build/cache');cache.mkdir(exist_ok=True,parents=True)
rows=[];curves=[[],[]]
for r in pd.read_csv(base/'reports/pilot/capacity.csv',dtype={'cell':str}).dropna(subset=['Ah_22']).itertuples():
 with np.load(base/('data/processed/cache/'+r.key+'.npz')) as f:
  t,v,i,T,s=[f[k] for k in ['t','v','i','T','s']]
 for j,code in enumerate([32,22]):
  z=np.where(s==code)[0]
  if not len(z):continue
  x,y,u,c=t[z]-t[z[0]],v[z],i[z],T[z]
  if not (np.isfinite([x,y,u,c]).all() and np.diff(x).max()<=15 and np.diff(x).min()>=0 and np.diff(z).max()==1):continue
  q=np.r_[0,np.cumsum(-(u[1:]+u[:-1])*np.diff(x)/7.2)]
  if not 3500<q[-1]<5400:continue
  if code==22:assert abs(q[-1]-r.Ah_22*1000)<.1
  np.savez(cache/f'{r.key}-{code}',t=x,v=y,i=u,T=c,q=q)
  rows.append((r.key,r.cell,r.split,r.temp,code,q[-1],r.Ah_22*1000))
  if r.split=='fit' and r.temp==23:
   assert str(r.cell) in ['057','131','S001','S019']
   curves[j].append(np.interp(np.arange(101)*q[-1]/100,np.maximum.accumulate(q),y)*1000)
a=pd.DataFrame(rows,columns='key cell split temp code cap reference'.split())
print(a.groupby(['split','code','temp']).size())
a.to_csv(cache/'index.csv',index=False)
with open('build/generated.h','w') as f:
 print('// Generated on fit cells only. Median mV vs discharged percentage, 23 C.',file=f)
 for series,name in zip(curves,['slow_mv','fast_mv']):
  y=np.minimum.accumulate(np.rint(np.median(series,axis=0))).astype(int)
  print('static const unsigned short '+name+'[101] = {',file=f)
  for k in range(0,101,10):print('    '+', '.join(map(str,y[k:k+10]))+',',file=f)
  print('};',file=f)
