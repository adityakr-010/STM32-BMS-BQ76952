import pandas as pd
import matplotlib.pyplot as plt
from pathlib import Path
p=Path('evidence')
d=pd.read_csv(p/'results.csv',dtype={'cell':str}).query('version=="v5" and split=="val"')
order=['light','steps','fast','mid','pauses']
d=d[d.kind.isin(order)]
assert len(d)==20 and d.error_pp.notna().all()
print(d.error_pp.abs().mean(),d.error_pp.abs().max())
fig,ax=plt.subplots(figsize=(10.5,4.4))
fig.subplots_adjust(left=.22,right=.79,top=.73,bottom=.18)
fig.text(.045,.90,'SOH error across simulated load profiles',weight='bold',fontsize=17,color='#14334b')
fig.text(.045,.81,'Each marker represents one checkup. Both cells contributed two checkups to each profile.',fontsize=11)
for j,(k,g) in enumerate(d.groupby('key')):
 cell=g.cell.iloc[0];c='#12578d' if cell=='021' else '#bc5319'
 ax.scatter(g.error_pp.abs(),[order.index(v)+(j-1.5)*.14 for v in g.kind],label='Cell '+cell if j%2==0 else None,s=56,marker='o' if cell=='021' else 'D',color=c)
ax.set(yticks=range(5),yticklabels=['Light loads','3 min steps','9 s steps','Mid-cycle start','With pauses'],xlim=(0,8),ylim=(4.5,-.5),xlabel='Absolute error (percentage points)')
ax.legend(frameon=False,loc='upper left',bbox_to_anchor=(1,1))
ax.spines[:].set_visible(False);ax.tick_params(length=0,pad=7);ax.grid(axis='x',alpha=.22);ax.set_axisbelow(True)
for ext in ['png','svg']:fig.savefig(p/('SOH-spread.'+ext),dpi=185)
