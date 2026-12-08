#include "strategies.hpp"

namespace elevate {

std::unique_ptr<IDispatchStrategy> makeStrategy(AlgorithmId id) {
    switch (id) {
        case AlgorithmId::Teacher: return makeTeacherStrategy();
        case AlgorithmId::Fcfs: return makeFcfsStrategy();
        case AlgorithmId::Nearest: return makeNearestStrategy();
        case AlgorithmId::Scan:
        case AlgorithmId::Look: return makeSweepStrategy(id);
        case AlgorithmId::Cost:
        case AlgorithmId::Predictive:
        case AlgorithmId::Adaptive: return makeCostStrategy(id);
    }
    return makeTeacherStrategy();
}

}  // namespace elevate
