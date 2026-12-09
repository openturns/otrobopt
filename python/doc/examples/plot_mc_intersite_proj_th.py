"""
Sequential space-filling design with mc-intersite-proj-th
==========================================================
"""

# %%
# This example demonstrates
# :class:`~otrobopt.MCIntersiteProjThExperiment`, a sequential
# space-filling design. Starting from a small initial design, new points
# are added one by one: at each iteration many uniform candidates are
# drawn in the domain and the one maximizing the intersite distance among
# those passing the projected-distance threshold is selected.

# %%
import math

import matplotlib.patches as patches
import matplotlib.pyplot as plt
import openturns as ot
import otrobopt

ot.RandomGenerator.SetSeed(0)

# %%
# Box domain: enrich the design in several batches to illustrate
# sequential enrichment. Points are colored per generation.
domain = ot.Interval([0.0, 0.0], [1.0, 1.0])
x0 = ot.Sample([[0.5, 0.5]])

experiment = otrobopt.MCIntersiteProjThExperiment(x0, domain)
print('alpha =', experiment.getAlpha())
print('candidate number factor =', experiment.getCandidateNumberFactor())

for _ in range(6):
    experiment.add(experiment.generate(4))
print('total design size =', experiment.getInputSample().getSize())
print('generation indices =', experiment.getGenerationIndices())

# %%
# Plot the initial point and each generation with its own color.
design = experiment.getInputSample()
generation = experiment.getGenerationIndices()
fig, ax = plt.subplots()
ax.scatter([p[0] for p in x0], [p[1] for p in x0], label='initial', zorder=3)
colors = plt.cm.tab10.colors
for g in range(1, len(generation)):
    xs = [design[i][0] for i in range(generation[g - 1], generation[g])]
    ys = [design[i][1] for i in range(generation[g - 1], generation[g])]
    ax.scatter(xs, ys, color=colors[(g - 1) % len(colors)], label=f'generation {g}')
ax.set_aspect('equal')
ax.set_xlim(domain.getLowerBound()[0], domain.getUpperBound()[0])
ax.set_ylim(domain.getLowerBound()[1], domain.getUpperBound()[1])
ax.legend()
plt.show()

# %%
# Disk domain: the same method restricted to a meshed disk. The mesh is
# built from a level set, and candidates are drawn uniformly in its
# bounding box and rejected outside the mesh.
diskFunc = ot.SymbolicFunction(['x', 'y'], ['(x-0.5)^2 + (y-0.5)^2'])
diskLevelSet = ot.LevelSet(diskFunc, ot.LessOrEqual(), 0.16)
diskMesh = ot.LevelSetMesher([20] * 2).build(
    diskLevelSet, ot.Interval([0.0, 0.0], [1.0, 1.0])
)
disk = ot.MeshDomain(diskMesh)

# Start from a few manually spread points inside the disk, then enrich
# sequentially as above.
x0disk = ot.Sample([[0.3, 0.4], [0.7, 0.4], [0.5, 0.75], [0.5, 0.3]])
assert all(disk.contains(x0disk))

diskExperiment = otrobopt.MCIntersiteProjThExperiment(x0disk, disk)
for _ in range(6):
    diskExperiment.add(diskExperiment.generate(4))
print('disk design size =', diskExperiment.getInputSample().getSize())
print('disk generation indices =', diskExperiment.getGenerationIndices())
assert all(disk.contains(diskExperiment.getInputSample()))

# %%
# Plot the space-filling design restricted to the disk, colored per
# generation.
diskDesign = diskExperiment.getInputSample()
diskGeneration = diskExperiment.getGenerationIndices()
fig, ax = plt.subplots()
ax.add_patch(patches.Circle((0.5, 0.5), 0.4, fill=False))
for g in range(1, len(diskGeneration)):
    xs = [diskDesign[i][0] for i in range(diskGeneration[g - 1], diskGeneration[g])]
    ys = [diskDesign[i][1] for i in range(diskGeneration[g - 1], diskGeneration[g])]
    ax.scatter(xs, ys, color=colors[(g - 1) % len(colors)], label=f'generation {g}')
ax.set_aspect('equal')
ax.set_xlim(0.0, 1.0)
ax.set_ylim(0.0, 1.0)
ax.legend(loc='upper right')
plt.show()

# %%
# Level set domain: a wavy strip clipped to the unit square. Candidates
# are drawn uniformly in the bounding box and rejected outside the strip.
stripFunc = ot.SymbolicFunction(
    ['x', 'y'], ['(y - 0.5 - 0.2*sin(2*pi_*x))^2']
)
strip = ot.LevelSet(stripFunc, ot.LessOrEqual(), 0.01)
strip.setLowerBound([0.0, 0.0])
strip.setUpperBound([1.0, 1.0])

stripExperiment = otrobopt.MCIntersiteProjThExperiment(x0, strip)
# Thin domains need a smaller alpha: the per-dimension thresholds scale
# with the bounding-box side lengths, so the default alpha = 0.5 is too
# strict here and (almost) every candidate fails the threshold, leaving
# the fallback (max projected distance) to place points close to existing
# ones. Lowering alpha restores intersite ranking (min pair distance
# 0.028 -> 0.086); raising the candidate number factor k does not help
# in that regime (0.028 -> 0.027 at k = 1000), it only refines selection
# once candidates actually pass the filter. alpha = 0 disables the
# threshold altogether (pure maximin on intersite distance).
stripExperiment.setAlpha(0.1)
for _ in range(6):
    stripExperiment.add(stripExperiment.generate(4))
print('strip design size =', stripExperiment.getInputSample().getSize())
print('strip generation indices =', stripExperiment.getGenerationIndices())
assert all(strip.contains(stripExperiment.getInputSample()))

# %%
# Plot the space-filling design restricted to the strip, with its bounds
# and points colored per generation.
stripDesign = stripExperiment.getInputSample()
stripGeneration = stripExperiment.getGenerationIndices()
xs = [i / 199.0 for i in range(200)]
center = [0.5 + 0.2 * math.sin(2 * math.pi * x) for x in xs]
lower = [c - 0.1 for c in center]
upper = [c + 0.1 for c in center]
fig, ax = plt.subplots()
ax.plot(xs, lower, color='black')
ax.plot(xs, upper, color='black')
for g in range(1, len(stripGeneration)):
    pxs = [stripDesign[i][0] for i in range(stripGeneration[g - 1], stripGeneration[g])]
    pys = [stripDesign[i][1] for i in range(stripGeneration[g - 1], stripGeneration[g])]
    ax.scatter(pxs, pys, color=colors[(g - 1) % len(colors)], label=f'generation {g}')
ax.set_aspect('equal')
ax.set_xlim(0.0, 1.0)
ax.set_ylim(0.0, 1.0)
ax.legend()
plt.show()
