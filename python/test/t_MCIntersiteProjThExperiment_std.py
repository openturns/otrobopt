#!/usr/bin/env python

import openturns as ot
import openturns.experimental as otexp
import openturns.testing as ott
import otrobopt

ot.RandomGenerator.SetSeed(0)

# 2D Interval domain
domain = ot.Interval([0.0, 0.0], [1.0, 1.0])
x0 = ot.Sample([[0.5, 0.5]])

# sequential design: generate is side-effect free, add updates the state
exp = otrobopt.MCIntersiteProjThExperiment(x0, domain)
assert exp.getInputSample().getSize() == 1
assert exp.getDomain().getDimension() == 2
ott.assert_almost_equal(exp.getAlpha(), 0.5)
assert exp.getCandidateNumberFactor() == 100
assert list(exp.getGenerationIndices()) == [1]

new = exp.generate(5)
assert new.getSize() == 5
assert new.getDimension() == 2
# generate alone does not modify the state
assert exp.getInputSample().getSize() == 1
assert list(exp.getGenerationIndices()) == [1]
assert all(domain.contains(new))
# explicit state update
exp.add(new)
assert exp.getInputSample().getSize() == 6
assert list(exp.getGenerationIndices()) == [1, 6]
assert all(domain.contains(exp.getInputSample()))

# second batch appends again (different increments)
new2 = exp.generate(2)
exp.add(new2)
assert new2.getSize() == 2
assert exp.getInputSample().getSize() == 8
assert list(exp.getGenerationIndices()) == [1, 6, 8]

# add of externally evaluated points also works and is validated
exp.add(ot.Sample([[0.1, 0.1]]))
assert exp.getInputSample().getSize() == 9
assert list(exp.getGenerationIndices()) == [1, 6, 8, 9]
with ott.assert_raises(TypeError):
    exp.add(ot.Sample([[2.0, 2.0]]))
assert exp.getInputSample().getSize() == 9
assert list(exp.getGenerationIndices()) == [1, 6, 8, 9]
with ott.assert_raises(TypeError):
    exp.add(ot.Sample([[0.1, 0.2, 0.3]]))
# empty add is a no-op
exp.add(ot.Sample(0, 2))
assert exp.getInputSample().getSize() == 9
assert list(exp.getGenerationIndices()) == [1, 6, 8, 9]

# empty initial design: first point drawn uniformly in domain
expEmpty = otrobopt.MCIntersiteProjThExperiment(ot.Sample(0, 2), domain)
newEmpty = expEmpty.generate(3)
assert newEmpty.getSize() == 3
assert expEmpty.getInputSample().getSize() == 0
expEmpty.add(newEmpty)
assert expEmpty.getInputSample().getSize() == 3
assert all(domain.contains(newEmpty))

# alpha=0: pure maximin, from center should go close to a corner
ot.RandomGenerator.SetSeed(1)
exp0 = otrobopt.MCIntersiteProjThExperiment(x0, domain)
exp0.setAlpha(0.0)
exp0.setCandidateNumberFactor(200)
corner = exp0.generate(1)
assert corner.getSize() == 1
assert exp0.getInputSample().getSize() == 1
exp0.add(corner)
assert exp0.getInputSample().getSize() == 2
ott.assert_almost_equal((corner[0] - x0[0]).norm(), 0.7, 0.15, 0.0)

# custom alpha / factor accessors
exp.setAlpha(0.3)
ott.assert_almost_equal(exp.getAlpha(), 0.3)
exp.setCandidateNumberFactor(50)
assert exp.getCandidateNumberFactor() == 50

# invalid inputs must raise
with ott.assert_raises(TypeError):
    otrobopt.MCIntersiteProjThExperiment(ot.Sample([[2.0, 2.0]]), domain)
with ott.assert_raises(TypeError):
    exp.setAlpha(-1.0)
with ott.assert_raises(TypeError):
    exp.setCandidateNumberFactor(0)

# MeshDomain support
mesh = ot.IntervalMesher([4, 4]).build(domain)
meshDomain = ot.MeshDomain(mesh)
expMesh = otrobopt.MCIntersiteProjThExperiment(x0, meshDomain)
newMesh = expMesh.generate(3)
assert newMesh.getSize() == 3
assert all(meshDomain.contains(newMesh))
expMesh.add(newMesh)
assert expMesh.getInputSample().getSize() == 4

# Thin MeshDomain in high dimension: the unit simplex has volume 1/d!
# versus 1 for its enclosing box, so plain rejection sampling from the
# box cannot fill the draw budget while UniformOverMesh samples the mesh
# directly
d = 8
verts = [[0.0] * d] + [[1.0 if j == i else 0.0 for j in range(d)] for i in range(d)]
thinMesh = ot.Mesh(verts, [list(range(d + 1))])
thinDomain = ot.MeshDomain(thinMesh)
thinSeed = ot.Sample([[1.0 / (d + 1)] * d])
assert all(thinDomain.contains(thinSeed))
expThin = otrobopt.MCIntersiteProjThExperiment(thinSeed, thinDomain)
newThin = expThin.generate(5)
assert newThin.getSize() == 5
assert all(thinDomain.contains(newThin))
# the old acceptance-rejection path from the enclosing box fails here
expThinBox = otrobopt.MCIntersiteProjThExperiment(thinSeed, thinDomain)
expThinBox.setDistribution(otexp.MultivariateUniform([0.0] * d, [1.0] * d))
with ott.assert_raises(TypeError):
    expThinBox.generate(5)
assert expThinBox.getInputSample().getSize() == 1

# LevelSet support (disk in [0, 1]^2)
lsFunc = ot.SymbolicFunction(["x", "y"], ["(x-0.5)^2 + (y-0.5)^2"])
levelSet = ot.LevelSet(lsFunc, ot.LessOrEqual(), 0.16)
levelSet.setLowerBound([0.0, 0.0])
levelSet.setUpperBound([1.0, 1.0])
expLS = otrobopt.MCIntersiteProjThExperiment(x0, levelSet)
newLS = expLS.generate(3)
assert newLS.getSize() == 3
assert all(levelSet.contains(newLS))
expLS.add(newLS)
assert expLS.getInputSample().getSize() == 4

# failed generate leaves state unchanged (deterministic rejection failure)
expFail = otrobopt.MCIntersiteProjThExperiment(x0, domain)
expFail.setDistribution(ot.Dirac([2.0, 2.0]))
sizeBefore = expFail.getInputSample().getSize()
genBefore = list(expFail.getGenerationIndices())
with ott.assert_raises(TypeError):
    expFail.generate(2)
assert expFail.getInputSample().getSize() == sizeBefore
assert list(expFail.getGenerationIndices()) == genBefore

# distribution is uniform over bounding box by default
dist = exp.getDistribution()
assert dist.getDimension() == 2

# an explicit uniform candidate distribution also works
expUni = otrobopt.MCIntersiteProjThExperiment(x0, domain)
expUni.setDistribution(otexp.MultivariateUniform([0.0, 0.0], [1.0, 1.0]))
newUni = expUni.generate(3)
assert newUni.getSize() == 3
assert all(domain.contains(newUni))

# save/load (requires libxml2)
if ot.PlatformInfo.HasFeature("libxml2"):
    import os

    fileName = "myStudy_MCIntersite.xml"
    try:
        study = ot.Study()
        study.setStorageManager(ot.XMLStorageManager(fileName))
        study.add("exp", exp)
        study.save()
        study2 = ot.Study()
        study2.setStorageManager(ot.XMLStorageManager(fileName))
        study2.load()
        expLoaded = otrobopt.MCIntersiteProjThExperiment()
        study2.fillObject("exp", expLoaded)
        assert expLoaded == exp
    finally:
        if os.path.exists(fileName):
            os.remove(fileName)
