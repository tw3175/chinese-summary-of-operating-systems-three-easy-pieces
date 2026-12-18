import csv
import matplotlib.pyplot as plt

pages = []
times = []

with open("result.csv") as f:
    for row in csv.DictReader(f):
        pages.append(int(row["pages"]))
        times.append(float(row["ns_per_access"]))

plt.plot(pages, times, marker="o")
plt.xscale("log", base=2)

plt.xlabel("Number of Pages")
plt.ylabel("Time per Access (ns)")
plt.title("TLB Size Measurement")

plt.grid()
plt.savefig("tlb.png", dpi=200)
