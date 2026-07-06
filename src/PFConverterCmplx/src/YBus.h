#pragma once
// Y-bus (nodal admittance matrix) assembly for the PFConverterCmplx plugin.
// Part 3 of the implementation plan (Decision B): assemble the SPARSE COMPLEX
// Ybus from a parsed MATPOWER case, feed it into a sparse::CmplxSolver via
// addTriple, and factorize() to validate non-singularity. Because the solver API
// has NO per-entry read-back, the same values are kept in a parallel ordered C++
// accumulator (diagonal vector + ordered off-diagonal map) used later for the
// .dmodl Y-parameter emission (Part 4).
//
// The accumulator stores the TRUE Ybus (diagonal = actual Ybus diagonal,
// off-diagonal = actual Ybus off-diagonal = -y/conj(a)). Per Decision A the
// .dmodl writer emits the diagonal as-is and the off-diagonal NEGATED (the series
// admittance side), so Part 4 negates Yij at emit time.
//
// Cross-platform: uses only sparse::, std::complex, std::vector/std::map and
// td::String. No platform-specific code.

#include "MatpowerCase.h"

#include <td/String.h>
#include <complex>
#include <vector>
#include <map>

namespace yb
{

struct YBus
{
    int n = 0;

    // True Ybus diagonal, indexed by bus index (0..n-1), matching mpc.buses order.
    std::vector<std::complex<double> > Yii;

    // True Ybus off-diagonals keyed by [fromBusId][toBusId]. Both maps are ordered,
    // giving deterministic ascending-bus-id emission (row major, neighbors sorted).
    std::map<int, std::map<int, std::complex<double> > > Yij;

    bool factorized = false;
};

// Assemble the sparse complex Ybus from mpc (Section 6 math), populate ybus,
// feed every entry into a sparse::CmplxSolver via addTriple, and factorize().
// Returns false and sets errMsg on failure (unknown bus id, singular matrix, ...).
bool buildYBus(const mp::Case& mpc, YBus& ybus, td::String& errMsg);

} // namespace yb
