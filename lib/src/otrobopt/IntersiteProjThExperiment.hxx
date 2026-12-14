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
#ifndef OTROBOPT_MCINTERSITEPROJTHEXPERIMENT_HXX
#define OTROBOPT_MCINTERSITEPROJTHEXPERIMENT_HXX

#include <openturns/PersistentObject.hxx>
#include <openturns/Domain.hxx>
#include <openturns/Sample.hxx>
#include <openturns/Distribution.hxx>
#include <openturns/Indices.hxx>

#include "otrobopt/OTRobOptprivate.hxx"

namespace OTROBOPT
{

/**
 * @class IntersiteProjThExperiment
 *
 * Monte-Carlo intersite-projected-distance with threshold sequential design.
 *
 * This implements the mc-intersite-proj-th method described in
 * K. Crombecq, "Surrogate Modelling of Noisy High-Dimensional Data",
 * PhD thesis, Ghent University, 2011, Chapter 2, Section 2.5.4.2, p. 58.
 *
 * The object holds the current design
 * as its state. Calling generate(n) selects n new points one by one
 * from the current design and returns only the new points, without
 * modifying the state. Call add() to append points (generated or
 * external) to the current design. There is no output sample: the
 * criterion is purely input-based (space-filling).
 *
 * At each iteration, a number of uniformly distributed candidates
 * proportional to the current design size is generated in the domain:
 * k * n candidates, where n is the current design size and k the number
 * of candidates generated per design point.
 * The two combined space-filling metrics are, for a design P:
 *
 * - the intersite distance (Eq. 2.1), the smallest Euclidean distance
 *   between two design points:
 *   idist(P) = min_{pi,pj in P} ||pi - pj||_2
 *
 * - the projected distance (Eq. 2.2), the smallest absolute
 *   single-coordinate difference between two design points:
 *   pdist(P) = min_{pi,pj in P} ||pi - pj||_{-inf}
 *            = min_{pi,pj in P} min_k |pi_k - pj_k|
 *
 * A candidate p is scored against the current design P with the
 * per-candidate versions d_inter(P, p) = min_{pi in P} ||pi - p||_2 and
 * d_proj(P, p) = min_{pi in P} ||pi - p||_{-inf} by (Eq. 2.7):
 *
 *   intersite-proj-th(P, p) = 0                          if min_{pi in P} ||pi - p||_{-inf} < d_min
 *                             min_{pi in P} ||pi - p||_2  otherwise
 *
 * The threshold is (Eq. 2.6):
 *
 *   d_min = 2 * alpha / n
 *
 * in the reference hypercube [-1, 1]^d. For a general bounded domain with
 * side lengths L_k (bounding box), the per-dimension thresholds
 * d_min^k = alpha * L_k / n are used, i.e. the normalized projected
 * distance min_{pi,k} |p_k - pi_k| / L_k is compared to alpha / n.
 * This coincides with Eq. 2.6 when all L_k = 2. Default alpha = 0.5 gives
 * the trade-off recommended in Figure 2.18.
 *
 * Candidates passing the threshold are ranked by intersite distance and
 * the one maximizing min_{pi in P} ||pi - p||_2 is selected. If no
 * candidate passes the threshold, the equation scores every candidate
 * zero: the candidate maximizing the normalized projected distance
 * min_{pi,k} |p_k - pi_k| / L_k is then selected instead, breaking ties
 * by intersite distance. For example, with domain [0, 1], initial design
 * [0.5] and alpha = 1, every candidate fails the threshold and the
 * fallback picks the candidate furthest from 0.5 in projected distance.
 */
class OTROBOPT_API IntersiteProjThExperiment
  : public OT::PersistentObject
{
  CLASSNAME
public:

  /** Default constructor */
  IntersiteProjThExperiment();

  /** Parameters constructor (current design + domain) */
  IntersiteProjThExperiment(const OT::Sample & inputSample,
                              const OT::Domain & domain);

  /** Virtual constructor */
  IntersiteProjThExperiment * clone() const override;

  /** Comparison operator */
  OT::Bool operator ==(const IntersiteProjThExperiment & other) const;
  using OT::PersistentObject::operator ==;

  /** String converter */
  OT::String __repr__() const override;

  /** Input sample (current design P) accessor */
  void setInputSample(const OT::Sample & inputSample);
  OT::Sample getInputSample() const;

  /** Domain accessor (Interval, MeshDomain or LevelSet) */
  void setDomain(const OT::Domain & domain);
  OT::Domain getDomain() const;

  /** Candidate distribution accessor.
   * By default this is the uniform distribution over the mesh for a
   * MeshDomain (reset by setDomain), and the uniform distribution over
   * the domain bounding box otherwise. A custom distribution may be set
   * to drive candidate generation; candidates are then drawn from it
   * and rejected outside the domain.
   */
  void setDistribution(const OT::Distribution & distribution);
  OT::Distribution getDistribution() const;

  /** Alpha (projected-distance threshold tolerance) accessor */
  void setAlpha(const OT::Scalar alpha);
  OT::Scalar getAlpha() const;

  /** Candidate number factor k (candidates per iteration = k * n) accessor */
  void setCandidateNumberFactor(const OT::UnsignedInteger factor);
  OT::UnsignedInteger getCandidateNumberFactor() const;

  /** Generation indices accessor (end index of each generation) */
  OT::Indices getGenerationIndices() const;

  /** Generate n new points from the current design (does not modify the state) */
  OT::Sample generate(const OT::UnsignedInteger size) const;

  /** Append points to the current design (explicit state update) */
  void add(const OT::Sample & sample);

  /** Method save() stores the object through the StorageManager */
  void save(OT::Advocate & adv) const override;

  /** Method load() reloads the object from the StorageManager */
  void load(OT::Advocate & adv) override;

private:
  /** Generate the requested number of candidates restricted to the domain */
  OT::Sample generateCandidates(const OT::UnsignedInteger needed) const;

  /** Get bounding box of the domain (works for Interval, MeshDomain or LevelSet) */
  void getBoundingBox(OT::Point & lowerBound, OT::Point & upperBound) const;

  /** Current design (state, enlarged by generate) */
  OT::Sample inputSample_;

  /** Allowed domain for new points */
  OT::Domain domain_;

  /** Candidate sampling distribution */
  OT::Distribution distribution_;

  /** Threshold tolerance, default 0.5 */
  OT::Scalar alpha_ = 0.5;

  /** Number of candidates per existing point, default 100 */
  OT::UnsignedInteger candidateNumberFactor_ = 100;

  /** End index of each generation (initial size + one entry per generate call) */
  OT::Indices generationIndices_;

}; /* class IntersiteProjThExperiment */

} /* namespace OTROBOPT */

#endif /* OTROBOPT_MCINTERSITEPROJTHEXPERIMENT_HXX */
