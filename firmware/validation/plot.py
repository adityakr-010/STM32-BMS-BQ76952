import numpy as np,pandas as pd,matplotlib.pyplot as plt
from pathlib import Path
p=Path('evidence')
d=pd.read_csv(p/'results.csv').query("split=='val' and version=='v5' and temp==23")
assert len(d)==50
plt.rcParams.update({'font.size':10,'axes.spines.right':False,'axes.spines.top':False,'axes.spines.left':False,'axes.edgecolor':'#b1c1cd','text.color':'#16324c','axes.labelcolor':'#16324c'})
fig,axes=plt.subplots(1,2,figsize=(11,5),gridspec_kw={'width_ratios':[.85,1.4]})
fig.subplots_adjust(left=.09,right=.96,top=.71,bottom=.26,wspace=.52)
for ax,groups,names,color,title in [(axes[0],['measured_32','measured_22'],['0.245 A','4.9 A'],'#18588b','Measured discharges'),(axes[1],['light','steps','fast','mid','pauses'],['Light loads','3 min steps','9 s steps','Mid-cycle start','With pauses'],'#008075','Modeled current changes')]:
 ax.set_title(title,loc='left',weight='bold',pad=14)
 for j,g in enumerate(groups):
  r=d[d.kind==g];e=r.error_pp.dropna().abs()
  ax.barh(j,e.mean(),color=color,height=.46)
  ax.text(e.mean()+.08,j,f'{e.mean():.2f}   ({len(e)}/{len(r)})',va='center',fontsize=10)
 ax.set(yticks=range(len(names)),yticklabels=names,xlim=(0,5.8),xlabel='Mean absolute error (pp)')
 ax.set_axisbelow(True);ax.grid(axis='x',alpha=.22);ax.invert_yaxis();ax.tick_params(length=0,pad=6)
fig.text(.055,.9,'Samsung 50E   /   Rest-free SOH estimates',fontsize=18,weight='bold')
fig.text(.055,.82,'First estimate per run at 23 °C   •   Parentheses show estimates / runs   •   Repeated checkups from two cells',fontsize=11)
fig.text(.055,.105,'Measured tests use each discharge’s own integrated capacity. Modeled tests use the matching 4.9 A reference.',fontsize=10)
fig.text(.055,.045,'The five simulated profiles reuse four pairs of measured curves. They test firmware behavior under changing loads.',fontsize=10)
for ext in ['png','svg']:fig.savefig(p/('SOH-v5.'+ext),dpi=190)
