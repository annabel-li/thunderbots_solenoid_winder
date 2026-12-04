"""Plot tension vs. time from a CSV with a header like:  time,reading   (time in ms, reading in g)

Usage:  python3 plot_tension.py my_log.csv
"""
import csv
import math
import sys

import matplotlib.pyplot as plt

# Angle the wire is bent through at the load-cell roller (degrees).
# Leave as None to plot the raw force on the load cell.
# Example: a 90 degree bend gives T = F / (2*sin(45 deg)) = F / 1.414
DEFLECTION_DEG = 45

filename = sys.argv[1] if len(sys.argv) > 1 else "tension_log.csv"

times = []      # seconds
values = []     # grams

with open(filename, newline="") as f:
    reader = csv.reader(f)
    next(reader, None)                      # skip the header row
    for row in reader:
        try:
            t_ms = float(row[0])
            v = float(row[1])
        except (ValueError, IndexError):
            continue                        # skip garbled or incomplete lines
        times.append(t_ms / 1000.0)
        values.append(v)

if not times:
    sys.exit("No valid rows found in " + filename)

t0 = times[0]
times = [t - t0 for t in times]             # start the time axis at 0

if DEFLECTION_DEG is None:
    ylabel = "Force on load cell (g)"
else:
    factor = 1.0 / (2.0 * math.sin(math.radians(DEFLECTION_DEG) / 2.0))
    values = [v * factor for v in values]
    ylabel = "Wire tension (g)"

plt.figure(figsize=(10, 4))
plt.plot(times, values)
plt.xlabel("Time (s)")
plt.ylabel(ylabel)
plt.title("Wire tension vs. time")
plt.grid(True)
plt.tight_layout()
plt.savefig("tension_plot.png", dpi=150)    # also saved as an image
plt.show()