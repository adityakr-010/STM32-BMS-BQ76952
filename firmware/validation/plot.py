"""Plot SOH error for the Samsung 50E validation runs."""
from pathlib import Path
import pandas as pd
import matplotlib.pyplot as plt

out = Path(__file__).resolve().parents[1] / "evidence"
data = pd.read_csv(out / "results.csv").query("version == 'v5' and split == 'val'")
groups = [
    ("Measured discharges", "#215783", [
        ("0.245 A at 23 °C", 23, "measured_32"),
        ("4.9 A at 23 °C", 23, "measured_22"),
        ("4.9 A at 10 °C", 10, "measured_22")]),
    ("Simulated loads", "#007c73", [
        ("Light loads", 23, "light"), ("3 min steps", 23, "steps"),
        ("9 s steps", 23, "fast"), ("Mid-cycle start", 23, "mid"),
        ("With pauses", 23, "pauses")])]
fig, ax = plt.subplots(figsize=(10, 5.4))
fig.subplots_adjust(left=.247, right=.95, top=.84, bottom=.11)
ink = "#172f43"
fig.text(.045, .909, "Mean absolute SOH error (percentage points)", color=ink, size=18, weight="bold")
ax.set(xlim=(0,3), ylim=(9.6,-.65), xticks=[0, .5, 1, 1.5, 2, 2.5, 3], yticks=[])
ax.spines[:].set_visible(False)
ax.tick_params(length=0, labelsize=11, colors="#46596b", pad=6)
ax.set_axisbelow(True)
row = 0
for heading, color, profiles in groups:
    ax.text(-.85, row, heading, weight="bold", color=color, fontsize=13, va="center")
    for tick in ax.get_xticks():
        ax.vlines(tick, row+.55, row+len(profiles)+.42, color="#dbe4ea", lw=1, zorder=0)
    for label, temp, kind in profiles:
        row += 1
        errors = data.loc[(data.temp==temp) & (data.kind==kind), "error_pp"]
        assert len(errors) and errors.notna().all()
        mae = errors.abs().mean()
        ax.barh(row, mae, height=.56, color=color)
        ax.text(-.075, row, label, ha="right", va="center", fontsize=12, color=ink)
        ax.text(mae+.04, row, f"{mae:.2f}", va="center", fontsize=12, color=ink)
    row += 1.2
for ext in ("png", "svg"):
    fig.savefig(out / ("SOH-v5." + ext), dpi=190)
