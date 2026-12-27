import sys
sys.path.insert(0, "tools")
from calibrate import fit
from telemetry import decode
g,c,e=fit([(v+8,v) for v in (-1000,-500,0,500,1000)])
assert g==3.7842 and c==8 and not e
try:
    fit([(-v,v) for v in (-1000,-500,0,500,1000)])
except ValueError:
    pass
else:
    raise AssertionError("Reversed sign accepted")
row=dict(ms=1000,state=3,fault=64,c1=4150,c2=3980,c3=3980,c4=3980,mA=0,soc=-1,soh=-1,
         chg_mW=0,dsg_mW=0,peak_mW=0,t1=230,t3=250,board=245,balance=0,reg=0)
assert "TRIPPED OV" in decode(row) and "SOH unknown" in decode(row)
print("Calibration fit, reversed sign rejection and SWD decoder OK")
from can_decode import decode as frame
assert frame('can0 511#B83878ECFFFFFFFF')==dict(stack_mV=14520,current_mA=-5000,soc_ppt=None,soh_ppt=None)
assert frame('can0 517#0000000024130000')['design_mAh']==4900
assert frame('can0 512#9CFF000000000080')['ts1_dC']==-100
assert frame('can0 512#FF') is None
print('CAN signs, capacity, unknown values and bad length OK')
assert frame('can0 514#0000000000000200')['soh_source']==2
assert frame('can0 514#0000000000000300')['soh_source']==3
