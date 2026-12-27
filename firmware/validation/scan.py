import numpy as np,pandas as pd,subprocess,sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
root=Path(sys.argv[1])
subprocess.run(['cc','-O3','-Isrc','validation/scan.c','-lm','-o','build/scan'],check=True)
def scan(r):
 with np.load(root/('data/processed/cache/'+r.key+'.npz')) as d:
  t=d['t'].astype(float);t-=t[0];x=np.array([t,d['v'],d['i'],d['T']],dtype='<f8');q=d['s'].astype('<i4')
 res=subprocess.check_output(['build/scan'],input=np.int32(len(t)).tobytes()+x.tobytes()+q.tobytes()).decode().splitlines()
 count,_,_,interruptions,gaps=map(int,res[-1].split(',')[1:])
 return [r.key,r.temp,r.Ah_22*1000,count,interruptions,gaps,'|'.join(res[:-1])]
a=pd.read_csv(root/'reports/pilot/capacity.csv').query("split=='val'")
with ThreadPoolExecutor(3) as pool:
 rows=list(pool.map(scan,a.itertuples()))
pd.DataFrame(rows,columns='key temp ref_mAh changes interrupted_windows gaps events'.split()).to_csv('evidence/scan.csv',index=False)
