#ifndef BAZAARBRIDGE_DSA_METRICS_H
#define BAZAARBRIDGE_DSA_METRICS_H

#include <string>

namespace bb {
namespace dsa {

/**
 * Records instrumentation details for a backend DSA operation so the UI
 * "DSA Details" panel and CLI can display live complexity & step counts.
 */
struct DsaMetric {
    std::string structure;
    std::string algorithm;
    std::string operation;
    int inputSize;
    int steps;
    std::string timeComplexity;
    std::string detail;

    DsaMetric()
        : inputSize(0), steps(0) {}

    DsaMetric(const std::string& s,
              const std::string& alg,
              const std::string& op,
              int n,
              int st,
              const std::string& tc,
              const std::string& det = "")
        : structure(s),
          algorithm(alg),
          operation(op),
          inputSize(n),
          steps(st),
          timeComplexity(tc),
          detail(det) {}
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_DSA_METRICS_H
