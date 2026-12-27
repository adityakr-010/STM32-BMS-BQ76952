"""Extra diagnostic challenges. Reuse the already compiled v5 replay."""
from pathlib import Path
import pandas as pd, numpy as np, subprocess
from scipy.signal import lfilter
rows=[]
for r in pd.read_csv('build/cache/index.csv').query("split=='val' and temp==23 and code==32").itertuples():
 def load(s):
  with np.load(f'build/cache/{r.key}-{s}.npz') as d:return d['q'],d['v'],d['T']
 q0,v0,t0=load(32);q1,v1,t1=load(22)
 for test in ['1A','2A','3A','4A','random','meter+50mA','meter-50mA','independent_noise','short']:
  rng=np.random.default_rng(203)
  a=(np.full(160000,float(test[0])) if test.endswith('A') and len(test)==2 else np.repeat(rng.uniform(.35,4.3,800),200))
  q=a.cumsum()/36
  n=np.searchsorted(q,1400 if test=='short' else .85*min(q0[-1],q1[-1]))
  a=a[:n];q=q[:n];f=(a-.245)/4.655;alpha=1-np.exp(-.1/40)
  lag=lfilter([alpha],[1,alpha-1],f,zi=[(1-alpha)*f[0]])[0]
  def mix(l,h):
   return (1-lag)*np.interp(q,np.maximum.accumulate(q0),l)+lag*np.interp(q,np.maximum.accumulate(q1),h)
  v=mix(v0,v1)-.025*(a-(.245+4.655*lag));temp=mix(t0,t1)
  i=-a
  if test=='meter+50mA':i+=.05
  if test=='meter-50mA':i-=.05
  if test=='independent_noise':
   i+=rng.normal(0,.02,n);v+=rng.normal(0,.005,n)
  z=np.rint(np.array([1000*v,1000*i,10*temp])).T.astype('<i4').tobytes()
  t,h,cap,fault,stop,lim,last,h2,source=map(int,subprocess.check_output(['build/v5'],input=z).split())
  rows.append([r.key,test,t/10 if t>=0 else None,cap,source,fault,h/10-r.reference/49 if t>=0 else None])
d=pd.DataFrame(rows,columns='key simulated_test seconds mAh source fault error_pp'.split())
d.to_csv('evidence/stress.csv',index=False)
print(d.groupby('simulated_test').error_pp.agg(['size','count',lambda x:x.abs().mean(),lambda x:x.abs().max()]))
