// Private factory declarations; the public interface is dispatcher/strategy.hpp.
#pragma once

#include <memory>

#include "elevate/dispatcher/strategy.hpp"

namespace elevate {

std::unique_ptr<IDispatchStrategy> makeTeacherStrategy();
std::unique_ptr<IDispatchStrategy> makeFcfsStrategy();
std::unique_ptr<IDispatchStrategy> makeNearestStrategy();
std::unique_ptr<IDispatchStrategy> makeSweepStrategy(AlgorithmId scanOrLook);
std::unique_ptr<IDispatchStrategy> makeCostStrategy(AlgorithmId costPredictiveOrAdaptive);

}  // namespace elevate
