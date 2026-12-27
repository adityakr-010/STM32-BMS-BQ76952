"""Human-readable view of captured SWD CSV. Never transmits."""
import argparse
import csv
from contextlib import nullcontext
import sys

FAULTS = "IO CONFIG STALE AFE SENSOR UV OV TEMP OCC OCD RESERVED IMBALANCE FET STOP BAL STARTUP".split()
STATES = ["WAIT", "READY", "ACTIVE", "TRIPPED"]


def pct(v):
    return "unknown" if v < 0 else f"{v/10:.1f}%"


def decode(row):
    d = {k: int(v) for k, v in row.items()}
    errors = "|".join(f for i, f in enumerate(FAULTS) if d["fault"] & (1 << i))
    cells = [d[f"c{i}"] for i in range(1, 5)]
    return (f"{d['ms']/1000:8.2f}s {STATES[d['state']]} {errors or 'OK'} "
            f"cells {cells}mV spread {max(cells)-min(cells)}mV "
            f"{d['mA'] / 1000:+.3f}A SOC {pct(d['soc'])} SOH {pct(d['soh'])} "
            f"SOP charge/discharge/pulse {d['chg_mW']/1000:.2f}/"
            f"{d['dsg_mW']/1000:.2f}/{d['peak_mW']/1000:.2f}W "
            f"T {d['t1']/10:.1f}/{d['t3']/10:.1f}/{d['board']/10:.1f}C "
            f"bal 0x{d['balance']:04X} profile 0x{d['reg']:04X}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", help="New CSV file for raw data")
    args = parser.parse_args()
    source = sys.stdin
    header = None
    with (open(args.log, "x", newline="") if args.log else nullcontext()) as out:
        for line in source:
            words = next(csv.reader([line.strip()]))
            if words[:2] == ["ms","state"]:
                if out and not header:
                    csv.writer(out).writerow(words)
                header = words
            elif header and len(words)==len(header):
                try:
                    print(decode(dict(zip(header,words))), flush=True)
                    if out:
                        csv.writer(out).writerow(words)
                        out.flush()
                except (ValueError, KeyError, IndexError):
                    print("Invalid SWD record", file=sys.stderr)

if __name__ == "__main__":
    main()
