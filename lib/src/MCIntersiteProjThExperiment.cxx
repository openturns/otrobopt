//                                               -*- C++ -*-
/**
 *  @brief MC intersite-proj-th sequential space-filling design
 *
 *  Copyright 2005-2026 Airbus-EDF-IMACS-ONERA-Phimeca
 *
 *  This library is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU Lesser General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU Lesser General Public License for more details.
 *
 *  You should have received a copy of the GNU Lesser General Public
 *  along with this library.  If not, see <http://www.gnu.org/licenses/>.
 *
 */
#include "otrobopt/MCIntersiteProjThExperiment.hxx"

#include <openturns/PersistentObjectFactory.hxx>
#include <openturns/Interval.hxx>
#include <openturns/MeshDomain.hxx>
#include <openturns/LevelSet.hxx>
#include <openturns/MultivariateUniform.hxx>
#include <openturns/UniformOverMesh.hxx>
#include <openturns/SpecFunc.hxx>

#include <cmath>

using namespace OT;

namespace OTROBOPT
{

CLASSNAMEINIT(MCIntersiteProjThExperiment)

static Factory<MCIntersiteProjThExperiment> Factory_MCIntersiteProjThExperiment;

/* Default constructor */
MCIntersiteProjThExperiment::MCIntersiteProjThExperiment()
  : PersistentObject()
  , inputSample_(0, 0)
  , generationIndices_(1, 0)
{
  // Nothing to do
}

/* Parameters constructor */
MCIntersiteProjThExperiment::MCIntersiteProjThExperiment(const Sample & inputSample,
    const Domain & domain)
  : PersistentObject()
  , inputSample_(0, 0)
  , generationIndices_(1, 0)
{
  setDomain(domain);
  setInputSample(inputSample);
}

/* Virtual constructor */
MCIntersiteProjThExperiment * MCIntersiteProjThExperiment::clone() const
{
  return new MCIntersiteProjThExperiment(*this);
}

/* Comparison operator */
Bool MCIntersiteProjThExperiment::operator ==(const MCIntersiteProjThExperiment & other) const
{
  if (this == &other) return true;
  return (inputSample_ == other.inputSample_) && (domain_ == other.domain_) && (distribution_ == other.distribution_) && (alpha_ == other.alpha_) && (candidateNumberFactor_ == other.candidateNumberFactor_) && (generationIndices_ == other.generationIndices_);
}

/* String converter */
String MCIntersiteProjThExperiment::__repr__() const
{
  OSS oss;
  oss << "class=" << GetClassName()
      << " name=" << getName()
      << " inputSample=" << inputSample_
      << " domain=" << domain_
      << " distribution=" << distribution_
      << " alpha=" << alpha_
      << " candidateNumberFactor=" << candidateNumberFactor_
      << " generationIndices=" << generationIndices_;
  return oss;
}

/* Input sample accessor */
void MCIntersiteProjThExperiment::setInputSample(const Sample & inputSample)
{
  if (domain_.getDimension() > 0)
  {
    if (inputSample.getSize() > 0)
    {
      if (inputSample.getDimension() != domain_.getDimension())
        throw InvalidArgumentException(HERE) << "Input sample dimension (" << inputSample.getDimension() << ") must match domain dimension (" << domain_.getDimension() << ")";
      const DomainImplementation::BoolCollection isIn(domain_.contains(inputSample));
      for (UnsignedInteger i = 0; i < isIn.getSize(); ++ i)
        if (!isIn[i]) throw InvalidArgumentException(HERE) << "Input sample point #" << i << " lies outside the domain";
    }
    else if (inputSample.getDimension() != 0 && inputSample.getDimension() != domain_.getDimension())
      throw InvalidArgumentException(HERE) << "Empty input sample dimension (" << inputSample.getDimension() << ") must be 0 or match domain dimension (" << domain_.getDimension() << ")";
  }
  inputSample_ = inputSample;
  generationIndices_ = Indices(1, inputSample_.getSize());
}

Sample MCIntersiteProjThExperiment::getInputSample() const
{
  return inputSample_;
}

/* Domain accessor */
void MCIntersiteProjThExperiment::setDomain(const Domain & domain)
{
  if (domain.getDimension() == 0) throw InvalidArgumentException(HERE) << "Domain dimension must be positive";
  if (domain_.getDimension() > 0 && domain.getDimension() != domain_.getDimension())
    throw InvalidArgumentException(HERE) << "Cannot change domain dimension from " << domain_.getDimension() << " to " << domain.getDimension();
  if (inputSample_.getDimension() != 0 && inputSample_.getDimension() != domain.getDimension())
    throw InvalidArgumentException(HERE) << "Input sample dimension (" << inputSample_.getDimension() << ") must match domain dimension (" << domain.getDimension() << ")";
  // this throws for unsupported domain types or unbounded/invalid boxes
  Domain previousDomain(domain_);
  domain_ = domain;
  try
  {
    Point lowerBound;
    Point upperBound;
    getBoundingBox(lowerBound, upperBound);
    // check existing input sample points against the new domain
    if (inputSample_.getSize() > 0)
    {
      const DomainImplementation::BoolCollection isIn(domain_.contains(inputSample_));
      for (UnsignedInteger i = 0; i < isIn.getSize(); ++ i)
        if (!isIn[i]) throw InvalidArgumentException(HERE) << "Existing input sample point #" << i << " lies outside the new domain";
    }
    // default candidate distribution: uniform over the mesh for MeshDomain
    // (exact sampling, no rejection even when the mesh is thin with respect
    // to its enclosing box), uniform over the bounding box otherwise
    if (const MeshDomain * p_mesh = dynamic_cast<const MeshDomain *>(domain_.getImplementation().get()))
    {
      distribution_ = UniformOverMesh(p_mesh->getMesh());
    }
    else
    {
      distribution_ = MultivariateUniform(lowerBound, upperBound);
    }
  }
  catch (...)
  {
    domain_ = previousDomain;
    throw;
  }
}

Domain MCIntersiteProjThExperiment::getDomain() const
{
  return domain_;
}

/* Distribution accessor */
void MCIntersiteProjThExperiment::setDistribution(const Distribution & distribution)
{
  if (domain_.getDimension() > 0 && distribution.getDimension() != domain_.getDimension())
    throw InvalidArgumentException(HERE) << "Distribution dimension (" << distribution.getDimension() << ") must match domain dimension (" << domain_.getDimension() << ")";
  distribution_ = distribution;
}

Distribution MCIntersiteProjThExperiment::getDistribution() const
{
  return distribution_;
}

/* Alpha accessor */
void MCIntersiteProjThExperiment::setAlpha(const Scalar alpha)
{
  if (!(alpha >= 0.0)) throw InvalidArgumentException(HERE) << "Alpha must be non-negative, got " << alpha;
  alpha_ = alpha;
}

Scalar MCIntersiteProjThExperiment::getAlpha() const
{
  return alpha_;
}

/* Candidate number factor accessor */
void MCIntersiteProjThExperiment::setCandidateNumberFactor(const UnsignedInteger factor)
{
  if (factor == 0) throw InvalidArgumentException(HERE) << "Candidate number factor must be positive";
  candidateNumberFactor_ = factor;
}

UnsignedInteger MCIntersiteProjThExperiment::getCandidateNumberFactor() const
{
  return candidateNumberFactor_;
}

/* Generation indices accessor */
Indices MCIntersiteProjThExperiment::getGenerationIndices() const
{
  return generationIndices_;
}

/* Bounding box of Interval, MeshDomain or LevelSet */
void MCIntersiteProjThExperiment::getBoundingBox(Point & lowerBound, Point & upperBound) const
{
  const DomainImplementation * p_impl = domain_.getImplementation().get();
  if (!p_impl) throw InvalidArgumentException(HERE) << "Empty domain";
  const Interval * p_interval = dynamic_cast<const Interval *>(p_impl);
  if (p_interval)
  {
    if (p_interval->isEmpty()) throw InvalidArgumentException(HERE) << "Interval domain is empty";
    const Interval::BoolCollection finiteLower(p_interval->getFiniteLowerBound());
    const Interval::BoolCollection finiteUpper(p_interval->getFiniteUpperBound());
    for (UnsignedInteger j = 0; j < p_interval->getDimension(); ++ j)
      if (!finiteLower[j] || !finiteUpper[j]) throw InvalidArgumentException(HERE) << "Interval domain must be bounded in all dimensions for uniform sampling";
    lowerBound = p_interval->getLowerBound();
    upperBound = p_interval->getUpperBound();
  }
  else if (const MeshDomain * p_mesh = dynamic_cast<const MeshDomain *>(p_impl))
  {
    lowerBound = p_mesh->getLowerBound();
    upperBound = p_mesh->getUpperBound();
  }
  else if (const LevelSet * p_level = dynamic_cast<const LevelSet *>(p_impl))
  {
    lowerBound = p_level->getLowerBound();
    upperBound = p_level->getUpperBound();
  }
  else throw InvalidArgumentException(HERE) << "Domain must be an Interval, a MeshDomain or a LevelSet, got " << domain_.getImplementation()->getClassName();
  // a LevelSet may only have its lower bound set: both bounds must be
  // complete before indexing them
  const UnsignedInteger dimension = domain_.getDimension();
  if (lowerBound.getDimension() != dimension || upperBound.getDimension() != dimension)
    throw InvalidArgumentException(HERE) << "Domain bounding box is incomplete, got lower bound dimension=" << lowerBound.getDimension() << " upper bound dimension=" << upperBound.getDimension() << " for domain dimension=" << dimension;
  if (dimension == 0) throw InvalidArgumentException(HERE) << "Domain dimension must be positive";
  for (UnsignedInteger j = 0; j < dimension; ++ j)
  {
    if (!(upperBound[j] > lowerBound[j]))
      throw InvalidArgumentException(HERE) << "Domain bounding box must have positive side lengths, got lower=" << lowerBound << " upper=" << upperBound;
    if (!std::isfinite(lowerBound[j]) || !std::isfinite(upperBound[j]))
      throw InvalidArgumentException(HERE) << "Domain bounds must be finite numbers";
  }
}

/* Generate candidates restricted to the domain (rejection using domain.contains) */
Sample MCIntersiteProjThExperiment::generateCandidates(const UnsignedInteger needed) const
{
  if (needed == 0) return Sample(0, domain_.getDimension());
  if (domain_.getDimension() == 0) throw InvalidArgumentException(HERE) << "Empty domain, cannot generate candidates";
  if (distribution_.getDimension() != domain_.getDimension())
    throw InvalidArgumentException(HERE) << "Distribution dimension (" << distribution_.getDimension() << ") must match domain dimension (" << domain_.getDimension() << ")";
  const UnsignedInteger dimension = domain_.getDimension();
  Sample result(0, dimension);
  // limit total draws to detect quasi-impossible rejection (domain volume
  // may be too small vs a custom sampling distribution; the default
  // MeshDomain distribution samples the mesh directly without rejection)
  const UnsignedInteger maxDraws = 10000 + 100 * needed;
  UnsignedInteger totalDraws = 0;
  while (result.getSize() < needed)
  {
    const UnsignedInteger remaining = needed - result.getSize();
    const UnsignedInteger batchSize = remaining;
    const Sample batch(distribution_.getSample(batchSize));
    totalDraws += batchSize;
    if (totalDraws > maxDraws && result.getSize() < needed)
      throw InvalidArgumentException(HERE) << "Could not generate " << needed << " candidates in the domain after " << totalDraws << " draws (domain volume may be too small vs sampling distribution)";
    const DomainImplementation::BoolCollection isIn(domain_.contains(batch));
    for (UnsignedInteger i = 0; i < batchSize; ++ i)
      if (isIn[i]) result.add(batch[i]);
  }
  return result;
}

/* Append points to the current design (explicit state update) */
void MCIntersiteProjThExperiment::add(const Sample & sample)
{
  if (domain_.getDimension() == 0) throw InvalidArgumentException(HERE) << "Empty domain, use setDomain with an Interval, MeshDomain or LevelSet";
  const UnsignedInteger dimension = domain_.getDimension();
  if (sample.getSize() == 0) return;
  if (sample.getDimension() != dimension)
    throw InvalidArgumentException(HERE) << "Sample dimension (" << sample.getDimension() << ") must match domain dimension (" << dimension << ")";
  if (inputSample_.getSize() > 0 && inputSample_.getDimension() != dimension)
    throw InvalidArgumentException(HERE) << "Input sample dimension (" << inputSample_.getDimension() << ") must match domain dimension (" << dimension << ")";
  const DomainImplementation::BoolCollection isIn(domain_.contains(sample));
  for (UnsignedInteger i = 0; i < isIn.getSize(); ++ i)
    if (!isIn[i]) throw InvalidArgumentException(HERE) << "Added sample point #" << i << " lies outside the domain";
  if (inputSample_.getSize() == 0)
  {
    if (inputSample_.getDimension() != 0 && inputSample_.getDimension() != dimension)
      throw InvalidArgumentException(HERE) << "Input sample dimension (" << inputSample_.getDimension() << ") must match domain dimension (" << dimension << ")";
    inputSample_ = Sample(0, dimension);
  }
  inputSample_.add(sample);
  generationIndices_.add(inputSample_.getSize());
}

/* Generate new points from the current design (does not modify the state) */
Sample MCIntersiteProjThExperiment::generate(const UnsignedInteger size) const
{
  if (domain_.getDimension() == 0) throw InvalidArgumentException(HERE) << "Empty domain, use setDomain with an Interval, MeshDomain or LevelSet";
  const UnsignedInteger dimension = domain_.getDimension();
  if (inputSample_.getSize() > 0 && inputSample_.getDimension() != dimension)
    throw InvalidArgumentException(HERE) << "Input sample dimension (" << inputSample_.getDimension() << ") must match domain dimension (" << dimension << ")";
  if (inputSample_.getSize() == 0 && inputSample_.getDimension() != 0 && inputSample_.getDimension() != dimension)
    throw InvalidArgumentException(HERE) << "Input sample dimension (" << inputSample_.getDimension() << ") must match domain dimension (" << dimension << ")";
  if (distribution_.getDimension() != dimension)
    throw InvalidArgumentException(HERE) << "Distribution dimension (" << distribution_.getDimension() << ") must match domain dimension (" << dimension << ")";
  if (size == 0) return Sample(0, dimension);
  Sample workingDesign(inputSample_);
  if (workingDesign.getSize() == 0 && workingDesign.getDimension() == 0)
    workingDesign = Sample(0, dimension);
  Point lowerBound;
  Point upperBound;
  getBoundingBox(lowerBound, upperBound);
  Point sideLengths(dimension);
  for (UnsignedInteger j = 0; j < dimension; ++ j)
    sideLengths[j] = upperBound[j] - lowerBound[j];

  Sample newPoints(0, dimension);
  for (UnsignedInteger s = 0; s < size; ++ s)
  {
    const UnsignedInteger n = workingDesign.getSize();
    if (n == 0)
    {
      // no reference points: pick a uniform point in the domain
      const Sample first(generateCandidates(1));
      workingDesign.add(first[0]);
      newPoints.add(first[0]);
      continue;
    }
    const UnsignedInteger nCandidates = candidateNumberFactor_ * n;
    const Sample candidates(generateCandidates(nCandidates));
    // normalized projected-distance threshold alpha / n (see header doc)
    const Scalar projThreshold = alpha_ / static_cast<Scalar>(n);
    UnsignedInteger bestIndex = 0;
    Scalar bestIntersite = -1.0;
    UnsignedInteger bestFallbackIndex = 0;
    Scalar bestFallbackProj = -1.0;
    Scalar bestFallbackIntersite = -1.0;
    Bool foundAdmissible = false;
    for (UnsignedInteger c = 0; c < nCandidates; ++ c)
    {
      Scalar minProjNorm = SpecFunc::MaxScalar;
      Scalar minIntersite = SpecFunc::MaxScalar;
      for (UnsignedInteger i = 0; i < n; ++ i)
      {
        Scalar projNorm = SpecFunc::MaxScalar;
        Scalar dist = 0.0;
        for (UnsignedInteger j = 0; j < dimension; ++ j)
        {
          const Scalar diff = std::abs(candidates(c, j) - workingDesign(i, j));
          const Scalar normed = diff / sideLengths[j];
          if (normed < projNorm) projNorm = normed;
          const Scalar d = candidates(c, j) - workingDesign(i, j);
          dist = std::hypot(dist, d);
        }
        if (projNorm < minProjNorm) minProjNorm = projNorm;
        if (dist < minIntersite) minIntersite = dist;
      }
      const Scalar intersite = minIntersite;
      const Bool admissible = (minProjNorm >= projThreshold);
      if (admissible)
      {
        if (!foundAdmissible || intersite > bestIntersite)
        {
          foundAdmissible = true;
          bestIntersite = intersite;
          bestIndex = c;
        }
      }
      // track fallback (max projected distance, tie-break by intersite)
      if ((minProjNorm > bestFallbackProj) || ((minProjNorm == bestFallbackProj) && (intersite > bestFallbackIntersite)))
      {
        bestFallbackProj = minProjNorm;
        bestFallbackIntersite = intersite;
        bestFallbackIndex = c;
      }
    } // candidates
    const UnsignedInteger selectedIndex = foundAdmissible ? bestIndex : bestFallbackIndex;
    workingDesign.add(candidates[selectedIndex]);
    newPoints.add(candidates[selectedIndex]);
  }
  return newPoints;
}

/* Method save() stores the object through the StorageManager */
void MCIntersiteProjThExperiment::save(Advocate & adv) const
{
  PersistentObject::save(adv);
  adv.saveAttribute("inputSample_", inputSample_);
  adv.saveAttribute("domain_", domain_);
  adv.saveAttribute("distribution_", distribution_);
  adv.saveAttribute("alpha_", alpha_);
  adv.saveAttribute("candidateNumberFactor_", candidateNumberFactor_);
  adv.saveAttribute("generationIndices_", generationIndices_);
}

/* Method load() reloads the object from the StorageManager */
void MCIntersiteProjThExperiment::load(Advocate & adv)
{
  PersistentObject::load(adv);
  adv.loadAttribute("inputSample_", inputSample_);
  adv.loadAttribute("domain_", domain_);
  adv.loadAttribute("distribution_", distribution_);
  adv.loadAttribute("alpha_", alpha_);
  adv.loadAttribute("candidateNumberFactor_", candidateNumberFactor_);
  adv.loadAttribute("generationIndices_", generationIndices_);
}

} /* namespace OTROBOPT */
