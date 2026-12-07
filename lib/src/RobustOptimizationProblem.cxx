//                                               -*- C++ -*-
/**
 *  @brief Robust optimization problem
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
 *  You should have received a copy of the GNU Lesser General Public License
 *  along with this library.  If not, see <http://www.gnu.org/licenses/>.
 *
 */
#include "otrobopt/RobustOptimizationProblem.hxx"
#include <otrobopt/MeasureEvaluationImplementation.hxx>
#include <openturns/PersistentObjectFactory.hxx>
#include <openturns/FunctionImplementation.hxx>

using namespace OT;

namespace OTROBOPT
{

CLASSNAMEINIT(RobustOptimizationProblem)

static Factory<RobustOptimizationProblem> Factory_RobustOptimizationProblem;


/* Default constructor */
RobustOptimizationProblem::RobustOptimizationProblem()
  : OptimizationProblemImplementation()
{
  // Nothing to do
}

RobustOptimizationProblem::RobustOptimizationProblem(const MeasureEvaluation & robustnessMeasure,
    const MeasureEvaluation & reliabilityMeasure)
  : OptimizationProblemImplementation()
{
  setRobustnessMeasure(robustnessMeasure);
  setReliabilityMeasure(reliabilityMeasure);
  if (robustnessMeasure.getDistribution() != reliabilityMeasure.getDistribution())
    throw InvalidArgumentException(HERE) << "Different measure distributions for objective and constraint";
}

RobustOptimizationProblem::RobustOptimizationProblem(const Function & objective,
    const MeasureEvaluation & reliabilityMeasure)
  : OptimizationProblemImplementation()
{
  setObjective(objective);
  setReliabilityMeasure(reliabilityMeasure);
}

RobustOptimizationProblem::RobustOptimizationProblem(const MeasureEvaluation & robustnessMeasure,
    const Function & inequalityConstraint)
  : OptimizationProblemImplementation()
{
  setRobustnessMeasure(robustnessMeasure);
  setInequalityConstraint(inequalityConstraint);
}


/* Virtual constructor method */
RobustOptimizationProblem * RobustOptimizationProblem::clone() const
{
  return new RobustOptimizationProblem(*this);
}

/* Objective dimension check */
void RobustOptimizationProblem::checkObjectiveDimension(const Function & objective) const
{
  if ((objective.getInputDimension() > 0) && (objective.getOutputDimension() != 1))
    throw InvalidDimensionException(HERE) << "The robust objective must be scalar, got output dimension "
                                          << objective.getOutputDimension();
}

void RobustOptimizationProblem::checkRobustnessMeasure(const MeasureEvaluation & robustnessMeasure) const
{
  if ((robustnessMeasure.getFunction().getInputDimension() > 0)
      && (robustnessMeasure.getImplementation()->getOutputDimension() != 1))
    throw InvalidDimensionException(HERE) << "The robust objective must be scalar, got output dimension "
                                          << robustnessMeasure.getImplementation()->getOutputDimension();
}

/* Objective function accessor */
void RobustOptimizationProblem::setObjective(const Function & objective)
{
  checkObjectiveDimension(objective);
  // A direct objective replacement invalidates the measure that installed the
  // previous objective.  setRobustnessMeasure() installs the measure function
  // itself and keeps the measure through the installingMeasure_ flag.
  if (!installingMeasure_)
    robustnessMeasure_ = MeasureEvaluation();
  OptimizationProblemImplementation::setObjective(objective);
}

void RobustOptimizationProblem::setInequalityConstraint(const Function & constraint)
{
  // Same rule as for the objective: a caller-installed inequality replaces
  // the reliability constraint, so the measure that installed the previous
  // one must not be reinstated by the canonicalizer.
  if (!installingMeasure_)
    reliabilityMeasure_ = MeasureEvaluation();
  OptimizationProblemImplementation::setInequalityConstraint(constraint);
}

/* String converter */
String RobustOptimizationProblem::__repr__() const
{
  OSS oss;
  oss << "class=" << RobustOptimizationProblem::GetClassName()
      << " robustnessMeasure=" << robustnessMeasure_
      << " reliabilityMeasure=" << reliabilityMeasure_;
  return oss;
}

/* Measure accessors */
void RobustOptimizationProblem::setRobustnessMeasure(const MeasureEvaluation & robustnessMeasure)
{
  checkRobustnessMeasure(robustnessMeasure);
  if (hasReliabilityMeasure()
      && (robustnessMeasure.getDistribution() != reliabilityMeasure_.getDistribution()))
    throw InvalidArgumentException(HERE) << "Different measure distributions for objective and constraint";
  robustnessMeasure_ = robustnessMeasure;
  installingMeasure_ = true;
  try
  {
    setObjective(FunctionImplementation(Evaluation(robustnessMeasure.getImplementation())));
  }
  catch (const Exception &)
  {
    installingMeasure_ = false;
    throw;
  }
  installingMeasure_ = false;
}

MeasureEvaluation RobustOptimizationProblem::getRobustnessMeasure() const
{
  if (!hasRobustnessMeasure()) throw InvalidArgumentException(HERE) << "No robustness measure defined";
  return robustnessMeasure_;
}

Bool RobustOptimizationProblem::hasRobustnessMeasure() const
{
  return robustnessMeasure_.getFunction().getInputDimension() > 0;
}

void RobustOptimizationProblem::setReliabilityMeasure(const MeasureEvaluation & reliabilityMeasure)
{
  if (hasRobustnessMeasure()
      && (reliabilityMeasure.getFunction().getInputDimension() > 0)
      && (robustnessMeasure_.getDistribution() != reliabilityMeasure.getDistribution()))
    throw InvalidArgumentException(HERE) << "Different measure distributions for objective and constraint";
  // Install the constraint before publishing the measure: a rejected
  // constraint must leave the previously accepted measure and inequality
  // consistent, so that a later canonicalization still sees a usable problem.
  installingMeasure_ = true;
  try
  {
    setInequalityConstraint(FunctionImplementation(Evaluation(reliabilityMeasure.getImplementation())));
  }
  catch (const Exception &)
  {
    installingMeasure_ = false;
    throw;
  }
  installingMeasure_ = false;
  reliabilityMeasure_ = reliabilityMeasure;
}

MeasureEvaluation RobustOptimizationProblem::getReliabilityMeasure() const
{
  if (!hasReliabilityMeasure()) throw InvalidArgumentException(HERE) << "No reliability measure defined";
  return reliabilityMeasure_;
}

Bool RobustOptimizationProblem::hasReliabilityMeasure() const
{
  return reliabilityMeasure_.getFunction().getInputDimension() > 0;
}

Distribution RobustOptimizationProblem::getDistribution() const
{
  Distribution distributionXi;
  if (hasRobustnessMeasure())
    distributionXi = getRobustnessMeasure().getDistribution();
  if (hasReliabilityMeasure())
    distributionXi = getReliabilityMeasure().getDistribution();
  return distributionXi;
}

/* Method save() stores the object through the StorageManager */
void RobustOptimizationProblem::save(Advocate & adv) const
{
  OptimizationProblemImplementation::save(adv);
  adv.saveAttribute("robustnessMeasure_", robustnessMeasure_);
  adv.saveAttribute("reliabilityMeasure_", reliabilityMeasure_);
}

/* Method load() reloads the object from the StorageManager */
void RobustOptimizationProblem::load(Advocate & adv)
{
  OptimizationProblemImplementation::load(adv);
  adv.loadAttribute("robustnessMeasure_", robustnessMeasure_);
  adv.loadAttribute("reliabilityMeasure_", reliabilityMeasure_);
}


} /* namespace OTROBOPT */
