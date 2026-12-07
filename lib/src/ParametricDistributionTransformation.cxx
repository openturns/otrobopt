//                                               -*- C++ -*-
/**
 *  @brief Parameter-aware distribution transformation
 *
 *  Copyright 2005-2026 Airbus-EDF-IMACS-ONERA-Phimeca
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.
 *
 *  You should have received a copy of the GNU Lesser General Public
 *  License along with this library; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307 USA
 *
 */
#include "otrobopt/ParametricDistributionTransformation.hxx"

#include <openturns/Description.hxx>
#include <openturns/DistributionTransformation.hxx>
#include <openturns/Exception.hxx>
#include <openturns/Normal.hxx>
#include <openturns/PersistentObjectFactory.hxx>
#include <openturns/ResourceMap.hxx>

#include <algorithm>
#include <cmath>

using namespace OT;

// The evaluation, gradient and hessian delegates below persist their state and
// are rebuilt by the OpenTURNS factory.  A Unity build at -O3 inlines their
// two-statement load() bodies into the factory, so the coverage data reports
// executed lines under a function whose entry block is never counted and the
// coverage job rejects the inconsistency although the tests pass.  Keeping the
// persistence entry points out of line avoids it.
#if defined(_MSC_VER)
#define OTROBOPT_NO_INLINE __declspec(noinline)
#elif defined(__GNUC__)
#define OTROBOPT_NO_INLINE __attribute__ ((noinline))
#else
#define OTROBOPT_NO_INLINE
#endif

namespace OTROBOPT
{

namespace
{

Bool isIdentity(const Indices & indices, const UnsignedInteger dimension)
{
  if (indices.getSize() != dimension)
    return false;
  for (UnsignedInteger i = 0; i < dimension; ++i)
    if (indices[i] != i)
      return false;
  return true;
}

Bool startsWith(const String & text, const String & prefix)
{
  return (text.size() >= prefix.size())
         && (text.compare(0, prefix.size(), prefix) == 0);
}

Indices defaultActiveParameter(const Distribution & distribution)
{
  const UnsignedInteger fullDimension = distribution.getParameterDimension();
  if (fullDimension == 0)
    return Indices();
  // There is no generic derivative with respect to the dependence
  // parameters, so they are inactive by default.  The other parameters of
  // composite, elliptical and copula-based distributions are active.
  Indices active(fullDimension, 1);
  try
  {
    const Description parameterDescription(distribution.getParameterDescription());
    // The correlation coefficients of the elliptical and normal copula
    // parametrizations are named R_i_j wherever they appear in the full
    // parameter vector.  A mixture of elliptical atoms, for instance,
    // concatenates one correlation block per atom.
    for (UnsignedInteger i = 0; i < fullDimension; ++i)
      if ((i < parameterDescription.getSize())
          && startsWith(parameterDescription[i], "R_"))
        active[i] = 0;

    // The other dependence parameters, for instance the parameter of a
    // copula, form the trailing block of the parameter collection.  Remove
    // it only when its description is really the trailing part of the full
    // parameter vector: some distributions, Student for example, prepend
    // their scalar parameters to every block of the collection.
    const Distribution::PointWithDescriptionCollection parameters(distribution.getParametersCollection());
    const UnsignedInteger size = parameters.getSize();
    if ((size > 1) && (parameterDescription.getSize() == fullDimension))
    {
      const PointWithDescription dependence(parameters[size - 1]);
      const UnsignedInteger dependenceDimension = dependence.getDimension();
      if ((dependenceDimension > 0) && (dependenceDimension < fullDimension))
      {
        const Description dependenceDescription(dependence.getDescription());
        Bool isTrailing = (dependenceDescription.getSize() == dependenceDimension);
        for (UnsignedInteger j = 0; isTrailing && (j < dependenceDimension); ++j)
          isTrailing = (dependenceDescription[j]
                        == parameterDescription[fullDimension - dependenceDimension + j]);
        if (isTrailing)
          for (UnsignedInteger j = 0; j < dependenceDimension; ++j)
            active[fullDimension - dependenceDimension + j] = 0;
      }
    }
  }
  catch (const Exception &)
  {
    // Keep all parameters active when the distribution does not decompose
    // its parameter vector.
  }
  Indices result(0);
  for (UnsignedInteger i = 0; i < fullDimension; ++i)
    if (active[i] == 1)
      result.add(i);
  return result;
}

Point selectActiveParameter(const Distribution & distribution,
                            const Indices & activeParameter)
{
  const Point fullParameter(distribution.getParameter());
  if (isIdentity(activeParameter, fullParameter.getDimension()))
    return fullParameter;
  Point parameter(activeParameter.getSize());
  for (UnsignedInteger i = 0; i < activeParameter.getSize(); ++i)
    parameter[i] = fullParameter[activeParameter[i]];
  return parameter;
}

Point expandActiveParameter(const Distribution & distribution,
                            const Indices & activeParameter,
                            const Point & parameter)
{
  const UnsignedInteger activeDimension = activeParameter.getSize();
  if (parameter.getDimension() != activeDimension)
    throw InvalidDimensionException(HERE) << "The parameter dimension ("
                                          << parameter.getDimension()
                                          << ") must match the active parameter dimension ("
                                          << activeDimension << ")";
  Point fullParameter(distribution.getParameter());
  for (UnsignedInteger i = 0; i < activeDimension; ++i)
    fullParameter[activeParameter[i]] = parameter[i];
  return fullParameter;
}

Description selectActiveParameterDescription(const Distribution & distribution,
    const Indices & activeParameter)
{
  const Description fullDescription(distribution.getParameterDescription());
  const UnsignedInteger fullDimension = distribution.getParameterDimension();
  if (fullDescription.getSize() != fullDimension)
    return Description::BuildDefault(activeParameter.getSize(), "s");
  if (isIdentity(activeParameter, fullDimension))
    return fullDescription;
  Description description(activeParameter.getSize());
  for (UnsignedInteger i = 0; i < activeParameter.getSize(); ++i)
    description[i] = fullDescription[activeParameter[i]];
  return description;
}

/* State shared by the evaluation, gradient and hessian delegates of a
   ParametricDistributionTransformation.  Each delegate owns a copy; the
   transformation rebuilds all three from the same state on every parameter or
   active-subset update, so a composition sees the same parameter dimension
   through its evaluation, gradient and hessian delegates as through the
   function implementation.  The delegates expose the active parameter
   subset. */
class ActiveParameterState
{
public:
  ActiveParameterState()
    : distribution_()
    , reference_()
    , usesStandardSpace_(false)
    , activeParameter_()
  {
    // Nothing to do
  }

  ActiveParameterState(const Distribution & distribution,
                       const Distribution & reference,
                       const Bool usesStandardSpace,
                       const Indices & activeParameter)
    : distribution_(distribution)
    , reference_(reference)
    , usesStandardSpace_(usesStandardSpace)
    , activeParameter_(activeParameter)
  {
    // Nothing to do
  }

  Point getParameter() const
  {
    return selectActiveParameter(distribution_, activeParameter_);
  }

  void setParameter(const Point & parameter)
  {
    const Point fullParameter(expandActiveParameter(distribution_, activeParameter_, parameter));
    if (fullParameter == distribution_.getParameter())
      return;
    Distribution candidate(distribution_.getImplementation()->clone());
    candidate.setParameter(fullParameter);
    distribution_ = candidate;
    cacheValid_ = false;
  }

  Description getParameterDescription() const
  {
    return selectActiveParameterDescription(distribution_, activeParameter_);
  }

  Point operator()(const Point & xi) const
  {
    updateTransformation();
    return transformation_(xi);
  }

  Matrix gradient(const Point & xi) const
  {
    updateTransformation();
    return transformation_.gradient(xi);
  }

  SymmetricTensor hessian(const Point & xi) const
  {
    updateTransformation();
    return transformation_.hessian(xi);
  }

  UnsignedInteger getInputDimension() const
  {
    return reference_.getDimension();
  }

  UnsignedInteger getOutputDimension() const
  {
    return distribution_.getDimension();
  }

  void save(Advocate & adv) const
  {
    adv.saveAttribute("distribution_", distribution_);
    adv.saveAttribute("reference_", reference_);
    adv.saveAttribute("usesStandardSpace_", usesStandardSpace_);
    adv.saveAttribute("activeParameter_", activeParameter_);
  }

  void load(Advocate & adv)
  {
    adv.loadAttribute("distribution_", distribution_);
    adv.loadAttribute("reference_", reference_);
    adv.loadAttribute("usesStandardSpace_", usesStandardSpace_);
    adv.loadAttribute("activeParameter_", activeParameter_);
    cacheValid_ = false;
  }

private:
  void updateTransformation() const
  {
    if (cacheValid_)
      return;
    if (usesStandardSpace_)
      transformation_ = distribution_.getInverseIsoProbabilisticTransformation();
    else
      transformation_ = DistributionTransformation(reference_, distribution_);
    cacheValid_ = true;
  }

  Distribution distribution_;
  Distribution reference_;
  Bool usesStandardSpace_ = false;
  Indices activeParameter_;
  mutable Function transformation_;
  mutable Bool cacheValid_ = false;
};

/* Parameter gradient of the transformation attached to a state.  The
   transformation and its evaluation delegate share this helper so that a
   composed function sees the same boundary-aware, magnitude-scaled finite
   difference as the transformation itself. */
Matrix computeParameterGradient(const ActiveParameterState & state,
                                const Point & xi)
{
  const Point parameter(state.getParameter());
  const UnsignedInteger parameterDimension = parameter.getDimension();
  const UnsignedInteger outputDimension = state.getOutputDimension();
  const Scalar epsilon = ResourceMap::GetAsScalar("Evaluation-ParameterEpsilon");
  Matrix gradient(parameterDimension, outputDimension);
  const Point output0(state(xi));
  for (UnsignedInteger i = 0; i < parameterDimension; ++i)
  {
    Point shifted(parameter);
    // Scale the step with the parameter magnitude: a fixed absolute step is
    // absorbed by rounding when the parameter is large, so that the shifted
    // parameter is equal to the original one and the difference reports a
    // null derivative.
    Scalar step = epsilon * std::max(1.0, std::abs(parameter[i]));
    shifted[i] += step;
    Point output;
    try
    {
      ActiveParameterState shiftedState(state);
      shiftedState.setParameter(shifted);
      output = shiftedState(xi);
    }
    catch (const Exception &)
    {
      // The forward step leaves the parameter domain (for example the upper
      // bound of a Uniform distribution): use a backward difference instead.
      step = -step;
      shifted = parameter;
      shifted[i] += step;
      ActiveParameterState shiftedState(state);
      shiftedState.setParameter(shifted);
      output = shiftedState(xi);
    }
    for (UnsignedInteger j = 0; j < outputDimension; ++j)
      gradient(i, j) = (output[j] - output0[j]) / step;
  }
  return gradient;
}

class ActiveParameterEvaluation
  : public EvaluationImplementation
{
  CLASSNAME
public:
  ActiveParameterEvaluation()
    : EvaluationImplementation()
  {
    // Nothing to do
  }

  explicit ActiveParameterEvaluation(const ActiveParameterState & state)
    : EvaluationImplementation()
    , state_(state)
  {
    // Nothing to do
  }

  ActiveParameterEvaluation * clone() const override
  {
    return new ActiveParameterEvaluation(*this);
  }

  Point operator()(const Point & xi) const override
  {
    return state_(xi);
  }

  Matrix parameterGradient(const Point & xi) const override
  {
    return computeParameterGradient(state_, xi);
  }

  // The delegate rebuilds its cached transformation on first use, which is not
  // safe under concurrent evaluation; declare it sequential as the wrapper
  // and ParameterAsInputEvaluation already do.
  Bool isParallel() const override
  {
    return false;
  }

  Point getParameter() const override
  {
    return state_.getParameter();
  }

  void setParameter(const Point & parameter) override
  {
    state_.setParameter(parameter);
  }

  Description getParameterDescription() const override
  {
    return state_.getParameterDescription();
  }

  UnsignedInteger getInputDimension() const override
  {
    return state_.getInputDimension();
  }

  UnsignedInteger getOutputDimension() const override
  {
    return state_.getOutputDimension();
  }

  void save(Advocate & adv) const override
  {
    EvaluationImplementation::save(adv);
    state_.save(adv);
  }

  OTROBOPT_NO_INLINE void load(Advocate & adv) override
  {
    EvaluationImplementation::load(adv);
    state_.load(adv);
  }

private:
  ActiveParameterState state_;
};

CLASSNAMEINIT(ActiveParameterEvaluation)

static Factory<ActiveParameterEvaluation> Factory_ActiveParameterEvaluation;

class ActiveParameterGradient
  : public GradientImplementation
{
  CLASSNAME
public:
  ActiveParameterGradient()
    : GradientImplementation()
  {
    // Nothing to do
  }

  explicit ActiveParameterGradient(const ActiveParameterState & state)
    : GradientImplementation()
    , state_(state)
  {
    // Nothing to do
  }

  ActiveParameterGradient * clone() const override
  {
    return new ActiveParameterGradient(*this);
  }

  Matrix gradient(const Point & xi) const override
  {
    return state_.gradient(xi);
  }

  Point getParameter() const override
  {
    return state_.getParameter();
  }

  void setParameter(const Point & parameter) override
  {
    state_.setParameter(parameter);
  }

  UnsignedInteger getInputDimension() const override
  {
    return state_.getInputDimension();
  }

  UnsignedInteger getOutputDimension() const override
  {
    return state_.getOutputDimension();
  }

  void save(Advocate & adv) const override
  {
    GradientImplementation::save(adv);
    state_.save(adv);
  }

  OTROBOPT_NO_INLINE void load(Advocate & adv) override
  {
    GradientImplementation::load(adv);
    state_.load(adv);
  }

private:
  ActiveParameterState state_;
};

CLASSNAMEINIT(ActiveParameterGradient)

static Factory<ActiveParameterGradient> Factory_ActiveParameterGradient;

class ActiveParameterHessian
  : public HessianImplementation
{
  CLASSNAME
public:
  ActiveParameterHessian()
    : HessianImplementation()
  {
    // Nothing to do
  }

  explicit ActiveParameterHessian(const ActiveParameterState & state)
    : HessianImplementation()
    , state_(state)
  {
    // Nothing to do
  }

  ActiveParameterHessian * clone() const override
  {
    return new ActiveParameterHessian(*this);
  }

  SymmetricTensor hessian(const Point & xi) const override
  {
    return state_.hessian(xi);
  }

  Point getParameter() const override
  {
    return state_.getParameter();
  }

  void setParameter(const Point & parameter) override
  {
    state_.setParameter(parameter);
  }

  UnsignedInteger getInputDimension() const override
  {
    return state_.getInputDimension();
  }

  UnsignedInteger getOutputDimension() const override
  {
    return state_.getOutputDimension();
  }

  void save(Advocate & adv) const override
  {
    HessianImplementation::save(adv);
    state_.save(adv);
  }

  OTROBOPT_NO_INLINE void load(Advocate & adv) override
  {
    HessianImplementation::load(adv);
    state_.load(adv);
  }

private:
  ActiveParameterState state_;
};

CLASSNAMEINIT(ActiveParameterHessian)

static Factory<ActiveParameterHessian> Factory_ActiveParameterHessian;

} /* anonymous namespace */

CLASSNAMEINIT(ParametricDistributionTransformation)

static Factory<ParametricDistributionTransformation> Factory_ParametricDistributionTransformation;

/* Default constructor */
ParametricDistributionTransformation::ParametricDistributionTransformation()
  : FunctionImplementation()
{
  // Nothing to do
}

/* Automatic reference constructor */
ParametricDistributionTransformation::ParametricDistributionTransformation(const Distribution & distribution)
  : FunctionImplementation()
{
  initialize(distribution, Distribution(), false);
}

/* Explicit reference constructor */
ParametricDistributionTransformation::ParametricDistributionTransformation(const Distribution & distribution,
    const Distribution & reference)
  : FunctionImplementation()
{
  initialize(distribution, reference, true);
}

/* Common initialization */
void ParametricDistributionTransformation::initialize(const Distribution & distribution,
    const Distribution & reference,
    const Bool hasReference)
{
  if (distribution.getDimension() == 0)
    throw InvalidArgumentException(HERE) << "The distribution must have a positive dimension";
  if (!distribution.isContinuous())
    throw InvalidArgumentException(HERE) << "Only continuous distributions are supported, got "
                                         << distribution.getImplementation()->getClassName();
  distribution_ = cloneDistribution(distribution);
  configureReference(reference, hasReference);
  activeParameter_ = GetDefaultActiveParameter(distribution_);
  refreshEvaluationDelegates();
}

/* Select the reference distribution */
void ParametricDistributionTransformation::configureReference(const Distribution & reference,
    const Bool hasReference)
{
  const Distribution standardDistribution(distribution_.getStandardDistribution());
  const Bool standardUsable = (standardDistribution.getDimension() == distribution_.getDimension())
                              && (standardDistribution == Normal(distribution_.getDimension()));
  if (hasReference)
  {
    if (reference.getDimension() != distribution_.getDimension())
      throw InvalidDimensionException(HERE) << "The reference dimension ("
                                            << reference.getDimension()
                                            << ") must match the distribution dimension ("
                                            << distribution_.getDimension() << ")";
    if (!reference.isContinuous())
      throw InvalidArgumentException(HERE) << "The reference distribution must be continuous, got "
                                           << reference.getImplementation()->getClassName();
    reference_ = cloneDistribution(reference);
    usesStandardSpace_ = standardUsable && (reference_ == standardDistribution);
  }
  else if (standardUsable)
  {
    reference_ = standardDistribution;
    usesStandardSpace_ = true;
  }
  else
  {
    reference_ = Normal(distribution_.getDimension());
    usesStandardSpace_ = false;
  }
}

/* Copy a distribution without sharing its implementation */
Distribution ParametricDistributionTransformation::cloneDistribution(const Distribution & distribution)
{
  return Distribution(distribution.getImplementation()->clone());
}

/* Virtual constructor */
ParametricDistributionTransformation * ParametricDistributionTransformation::clone() const
{
  return new ParametricDistributionTransformation(*this);
}

/* Invalidate the cached transformation */
void ParametricDistributionTransformation::invalidateCache() const
{
  transformation_ = Function();
  cachedParameter_ = Point();
  cacheValid_ = false;
}

/* Build the transformation for the current parameter */
void ParametricDistributionTransformation::updateTransformation() const
{
  if (cacheValid_ && (cachedParameter_ == getFullParameter()))
    return;
  const Distribution distribution(cloneDistribution(distribution_));
  if (usesStandardSpace_)
    transformation_ = distribution.getInverseIsoProbabilisticTransformation();
  else
    transformation_ = DistributionTransformation(reference_, distribution);
  cachedParameter_ = getFullParameter();
  cacheValid_ = true;
}

/* Rebuild the transformation and keep the composition delegates in sync */
void ParametricDistributionTransformation::refreshEvaluationDelegates()
{
  // The evaluation and gradient delegates are what a composed function
  // evaluates, and updateTransformation() only rebuilds transformation_.
  // Invalidating here guarantees that every rebuild of transformation_ goes
  // through this method, so the delegates cannot lag behind the parameter.
  invalidateCache();
  updateTransformation();
  const ActiveParameterState state(distribution_, reference_, usesStandardSpace_, activeParameter_);
  setEvaluation(Evaluation(new ActiveParameterEvaluation(state)));
  setGradient(Gradient(new ActiveParameterGradient(state)));
  setHessian(Hessian(new ActiveParameterHessian(state)));
}

/* Evaluation */
Point ParametricDistributionTransformation::operator()(const Point & xi) const
{
  updateTransformation();
  return transformation_(xi);
}

Sample ParametricDistributionTransformation::operator()(const Sample & xi) const
{
  updateTransformation();
  return transformation_(xi);
}

/* Gradient against the reference coordinates */
Matrix ParametricDistributionTransformation::gradient(const Point & xi) const
{
  updateTransformation();
  return transformation_.gradient(xi);
}

/* Gradient against the distribution parameter */
Matrix ParametricDistributionTransformation::parameterGradient(const Point & xi) const
{
  updateTransformation();
  const ActiveParameterState state(distribution_, reference_, usesStandardSpace_, activeParameter_);
  return computeParameterGradient(state, xi);
}

/* Distribution accessors */
Distribution ParametricDistributionTransformation::getDistribution() const
{
  return cloneDistribution(distribution_);
}

Distribution ParametricDistributionTransformation::getReferenceDistribution() const
{
  return cloneDistribution(reference_);
}

Bool ParametricDistributionTransformation::usesStandardSpace() const
{
  return usesStandardSpace_;
}

/* Active parameter accessors */
Point ParametricDistributionTransformation::getParameter() const
{
  return selectActiveParameter(distribution_, activeParameter_);
}

void ParametricDistributionTransformation::setParameter(const Point & parameter)
{
  setFullParameter(expandActiveParameter(distribution_, activeParameter_, parameter));
}

Description ParametricDistributionTransformation::getParameterDescription() const
{
  return selectActiveParameterDescription(distribution_, activeParameter_);
}

UnsignedInteger ParametricDistributionTransformation::getParameterDimension() const
{
  return activeParameter_.getSize();
}

/* Full parameter accessors */
Point ParametricDistributionTransformation::getFullParameter() const
{
  return distribution_.getParameter();
}

void ParametricDistributionTransformation::setFullParameter(const Point & parameter)
{
  const UnsignedInteger fullDimension = distribution_.getParameterDimension();
  if (parameter.getDimension() != fullDimension)
    throw InvalidDimensionException(HERE) << "The full parameter dimension ("
                                          << parameter.getDimension()
                                          << ") must match the distribution parameter dimension ("
                                          << fullDimension << ")";
  // Repeating the current parameter must not rebuild the cached
  // transformation: the measure integration sets the same parameter at every
  // integration point.
  if (parameter == distribution_.getParameter())
    return;
  Distribution candidate(cloneDistribution(distribution_));
  candidate.setParameter(parameter);
  distribution_ = candidate;
  refreshEvaluationDelegates();
}

Description ParametricDistributionTransformation::getFullParameterDescription() const
{
  return distribution_.getParameterDescription();
}

/* Active parameter indices */
Indices ParametricDistributionTransformation::getActiveParameter() const
{
  return activeParameter_;
}

void ParametricDistributionTransformation::setActiveParameter(const Indices & active)
{
  Indices sorted(active);
  std::sort(sorted.begin(), sorted.end());
  const auto last = std::unique(sorted.begin(), sorted.end());
  if (last != sorted.end())
    throw InvalidArgumentException(HERE) << "Active parameter indices must be unique";
  const UnsignedInteger fullDimension = distribution_.getParameterDimension();
  for (UnsignedInteger i = 0; i < active.getSize(); ++i)
    if (active[i] >= fullDimension)
      throw InvalidArgumentException(HERE) << "Active parameter index " << active[i]
                                           << " is out of range [0, " << fullDimension << ")";
  activeParameter_ = active;
  refreshEvaluationDelegates();
}

/* Default active parameter indices for a distribution */
Indices ParametricDistributionTransformation::GetDefaultActiveParameter(const Distribution & distribution)
{
  return defaultActiveParameter(distribution);
}

/* Dimension accessors */
UnsignedInteger ParametricDistributionTransformation::getInputDimension() const
{
  return reference_.getDimension();
}

UnsignedInteger ParametricDistributionTransformation::getOutputDimension() const
{
  return distribution_.getDimension();
}

Description ParametricDistributionTransformation::getInputDescription() const
{
  const Description description(reference_.getDescription());
  if (description.getSize() == getInputDimension())
    return description;
  return Description::BuildDefault(getInputDimension(), "xi");
}

Description ParametricDistributionTransformation::getOutputDescription() const
{
  const Description description(distribution_.getDescription());
  if (description.getSize() == getOutputDimension())
    return description;
  return Description::BuildDefault(getOutputDimension(), "theta");
}

/* Parallel accessor */
Bool ParametricDistributionTransformation::isParallel() const
{
  return false;
}

/* String converter */
String ParametricDistributionTransformation::__repr__() const
{
  OSS oss;
  oss << "class=" << ParametricDistributionTransformation::GetClassName()
      << " distribution=" << distribution_
      << " reference=" << reference_
      << " usesStandardSpace=" << usesStandardSpace_;
  return oss;
}

/* Method save() stores the object through the StorageManager */
void ParametricDistributionTransformation::save(Advocate & adv) const
{
  FunctionImplementation::save(adv);
  adv.saveAttribute("distribution_", distribution_);
  adv.saveAttribute("reference_", reference_);
  adv.saveAttribute("usesStandardSpace_", usesStandardSpace_);
  adv.saveAttribute("activeParameter_", activeParameter_);
}

/* Method load() reloads the object from the StorageManager */
void ParametricDistributionTransformation::load(Advocate & adv)
{
  FunctionImplementation::load(adv);
  adv.loadAttribute("distribution_", distribution_);
  adv.loadAttribute("reference_", reference_);
  adv.loadAttribute("usesStandardSpace_", usesStandardSpace_);
  if (adv.hasAttribute("activeParameter_"))
    adv.loadAttribute("activeParameter_", activeParameter_);
  else
    activeParameter_ = GetDefaultActiveParameter(distribution_);
  const UnsignedInteger fullDimension = distribution_.getParameterDimension();
  Bool valid = true;
  for (UnsignedInteger i = 0; i < activeParameter_.getSize(); ++i)
    if (activeParameter_[i] >= fullDimension)
      valid = false;
  if (!valid)
    activeParameter_ = GetDefaultActiveParameter(distribution_);
  refreshEvaluationDelegates();
}

} /* namespace OTROBOPT */
