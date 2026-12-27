"""Fit a current correction from independent references. Does not modify firmware."""
import csv
import math
import sys

def fit(samples, old_gain=3.7842):
    if len(samples)<5 or not all(math.isfinite(x) and math.isfinite(y) for x,y in samples):
        raise ValueError("Use at least five finite measurements")
    refs=[y for _,y in samples]
    if min(refs)>=0 or max(refs)<=0 or 0 not in refs:
        raise ValueError("Include both signs and a true zero")
    x0=sum(x for x,_ in samples)/len(samples)
    y0=sum(refs)/len(samples)
    den=sum((x-x0)**2 for x,_ in samples)
    if not den:
        raise ValueError("No change in the indicated current")
    slope=sum((x-x0)*(y-y0) for x,y in samples)/den
    offset=round(slope*x0-y0)
    err=max(abs(slope*x-offset-y) for x,y in samples)
    if not .9<slope<1.1 or abs(offset)>100:
        raise ValueError("Check shunt, polarity, offset and units before fitting")
    return slope*old_gain,offset,err

if __name__=="__main__":
    with open(sys.argv[1],encoding="utf-8-sig") as f:
        data=[(float(row["reported_mA"]),float(row["reference_mA"])) for row in csv.DictReader(f)]
    g,c,e=fit(data)
    print(f"Candidate CC_GAIN {g:.7f}f, CURRENT_OFFSET_MA {c}, max fit residual {e:.2f} mA")
