"""Read classic candump lines such as can0 510#740E740E740E740E. Never transmits."""
import re,struct,sys,json
labels=[
'cell1_mV cell2_mV cell3_mV cell4_mV',
'stack_mV current_mA soc_ppt soh_ppt',
'ts1_dC ts3_dC fet_dC balance_mask',
'state faults fet_status alarm',
'charge_mA discharge_mA peak_mA soh_source',
'charge_dW discharge_dW peak_dW learned_mAh',
'safety_ab safety_c pf_ab pf_cd',
'failed_register can_drops_mod65536 design_mAh bench',
'r1_0p1mOhm r2_0p1mOhm r3_0p1mOhm r4_0p1mOhm',
'cycles_low cycles_high events_mod65536 last_fault']
def decode(line):
    m=re.search(r'(?<!\w)51([0-9])#([0-9a-fA-F]{16})(?!\w)',line)
    if not m:return None
    i=int(m[1])
    values=list(struct.unpack('<'+{1:'HhHH',2:'hhhH'}.get(i,'4H'),bytes.fromhex(m[2])))
    if i==1:
        values[2:]=[None if v==65535 else v for v in values[2:]]
    result=dict(zip(labels[i].split(),values))
    if i==9:result['equivalent_cycles']=(values[0]+65536*values[1])/1000
    return result
if __name__=='__main__':
    for line in sys.stdin:
        out=decode(line)
        if out:print(json.dumps(out),flush=True)
