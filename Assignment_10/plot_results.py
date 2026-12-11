import csv
import matplotlib.pyplot as plt

with open("results.csv", newline="", encoding="utf-8") as csv_file:
    rows = list(csv.DictReader(csv_file))

frames = [int(row["Frames"]) for row in rows]
page_faults = [int(row["Page_Faults"]) for row in rows]

plt.figure(figsize=(9, 6))
plt.plot(frames, page_faults, marker="o", linewidth=2)
plt.title("Second-Chance Page Replacement")
plt.xlabel("Number of Memory Frames")
plt.ylabel("Number of Page Faults")
plt.xticks(frames)
plt.grid(True, linestyle="--", alpha=0.6)
plt.tight_layout()
plt.savefig("page_faults_plot.png", dpi=300)
plt.show()
