"""Run from the v5 directory after prepare.py. Pass original v4 directory."""
import subprocess as sp, numpy as np,pandas as pd,sys
from pathlib import Path
cache=Path('build/cache')
idx=pd.read_csv(cache/'index.csv',dtype={'cell':str})
for version,src in [('v4',Path(sys.argv[1])/'src'),('v5',Path('src'))]:
 sp.run(['cc','-O3','-std=c11','-I',src,*(['-DOLD'] if version=='v4' else []),'validation/replay.c',src/'bms.c','-lm','-o','build/'+version],check=True)
rows=[]
def data(r,code):
 with np.load(cache/f'{r.key}-{code}.npz') as d:return [d[k] for k in ['t','v','i','T','q']]
def run(r,kind,v,i,T,reference,offset=0):
 z=np.rint(np.array([1000*v,1000*i,10*T])).T.astype('<i4').tobytes()
 for ver in ['v4','v5']:
  a,h,c,f,n,limit,last,last_h,source=map(int,sp.check_output(['build/'+ver,'build/'+ver+'.tmp'],input=z).split())
  ref=reference/49
  rows.append([r.key,r.cell,r.split,r.temp,kind,offset,ver,ref,a/10 if a>=0 else None,h/10 if h>=0 else None,h/10-ref if h>=0 else None,last_h/10-ref if last_h>=0 else None,f,(n-1)/10,source])
 assert Path('build/v4.tmp').read_bytes()==Path('build/v5.tmp').read_bytes(),r.key
for r in idx.itertuples():
 t,v,i,T,q=data(r,r.code)
 g=np.arange(0,t[-1],.1)
 run(r,'measured_'+str(r.code),*(np.interp(g,t,x) for x in (v,i,T)),q[-1])
 if r.code!=32 or r.temp!=23: continue
 # Construct changing-load challenges at equal discharged mAh, not equal SOC.
 # Voltage endpoints are measured. Current schedules and transitions are modeled.
 _,vh,_,Th,qh=data(r,22)
 for name,seq,period,offset in [('steps',[.55,2.25,4.1,1.2],180,0),('fast',[3.7,.5,2.2,1.4],9,0),('mid',[1.,2.,3.,4.],50,800),('light',[.35,.6,.8,1.1],120,0),('pauses',[1.6,0,3.5,2.1],30,0)]:
  g=np.arange(0,24000,.1);amps=np.array(seq)[(g//period).astype(int)%len(seq)]
  depth=offset+np.cumsum(amps)/36
  n=np.searchsorted(depth,min(q[-1],qh[-1])*.85);amps=amps[:n];depth=depth[:n]
  frac=np.clip((amps-.245)/4.655,0,1)
  low=np.interp(depth,np.maximum.accumulate(q),v)
  high=np.interp(depth,np.maximum.accumulate(qh),vh)
  # Independent 20 s lag for the polarization component with a 22 milliohm ohmic term.
  from scipy.signal import lfilter
  alpha=1-np.exp(-.1/20)
  lag=lfilter([alpha],[1,alpha-1],frac,zi=[(1-alpha)*frac[0]])[0]
  volts=low+(high-low)*lag-.022*(amps-(.245+4.655*lag))
  temp=np.interp(depth,q,T)*(1-lag)+np.interp(depth,qh,Th)*lag
  run(r,name,volts,-amps,temp,qh[-1],offset)
df=pd.DataFrame(rows,columns='key cell split temp kind offset_mAh version reference_pct first_s soh_pct error_pp last_error_pp fault stop_s source'.split())
df.to_csv('evidence/results.csv',index=False)
for split in ['fit','val']:
 a=df[df.split==split].copy()
 print(split)
 print(a.groupby(['version','kind','temp']).error_pp.agg(['size','count',lambda x:x.abs().mean(),lambda x:x.abs().max()]).to_string())
print('Control, SOC, SOP, mode, mask and fault regression matched on',len(df)//2,'records.')
a=df.query("split=='val' and version=='v5' and temp==23")
slow=a.query("kind=='measured_32'").merge(a.query("kind=='measured_22'")[['key','reference_pct']],on='key',suffixes=('_slow','_1C'))
slow['vs_1C_pp']=slow.soh_pct-slow.reference_pct_1C
slow.to_csv('evidence/slow_comparison.csv',index=False)
print('Slow discharge vs same-checkup 1C capacity, pp',slow.vs_1C_pp.abs().mean())
