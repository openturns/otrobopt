#!/usr/bin/env python

import openturns as ot
import openturns.testing as ott
import otrobopt

ot.RandomGenerator.SetSeed(0)

# 2D Interval domain
domain = ot.Interval([0.0, 0.0], [1.0, 1.0])
x0 = ot.Sample([[0.5, 0.5]])

# sequential design: generate appends to the state
exp = otrobopt.MCIntersiteProjThExperiment(x0, domain)
assert exp.getInputSample().getSize() == 1
assert exp.getDomain().getDimension() == 2
ott.assert_almost_equal(exp.getAlpha(), 0.5)
assert exp.getCandidateNumberFactor() == 100
assert list(exp.getGenerationIndices()) == [1]

new = exp.generate(5)
assert new.getSize() == 5
assert new.getDimension() == 2
# state was enlarged
assert exp.getInputSample().getSize() == 6
assert list(exp.getGenerationIndices()) == [1, 6]
assert all(domain.contains(new))
assert all(domain.contains(exp.getInputSample()))

# second batch appends again (different increments)
new2 = exp.generate(2)
assert new2.getSize() == 2
assert exp.getInputSample().getSize() == 8
assert list(exp.getGenerationIndices()) == [1, 6, 8]

# empty initial design: first point drawn uniformly in domain
expEmpty = otrobopt.MCIntersiteProjThExperiment(ot.Sample(0, 2), domain)
newEmpty = expEmpty.generate(3)
assert newEmpty.getSize() == 3
assert expEmpty.getInputSample().getSize() == 3
assert all(domain.contains(newEmpty))

# alpha=0: pure maximin, from center should go close to a corner
ot.RandomGenerator.SetSeed(1)
exp0 = otrobopt.MCIntersiteProjThExperiment(x0, domain)
exp0.setAlpha(0.0)
exp0.setCandidateNumberFactor(200)
corner = exp0.generate(1)
assert corner.getSize() == 1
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

# LevelSet support (disk in [0, 1]^2)
lsFunc = ot.SymbolicFunction(["x", "y"], ["(x-0.5)^2 + (y-0.5)^2"])
levelSet = ot.LevelSet(lsFunc, ot.LessOrEqual(), 0.16)
levelSet.setLowerBound([0.0, 0.0])
levelSet.setUpperBound([1.0, 1.0])
expLS = otrobopt.MCIntersiteProjThExperiment(x0, levelSet)
newLS = expLS.generate(3)
assert newLS.getSize() == 3
assert all(levelSet.contains(newLS))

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
