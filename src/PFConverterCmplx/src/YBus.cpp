#include "YBus.h"

#include <sparse/ISolver.h>

#include <cmath>
#include <cstdio>

namespace yb
{

namespace
{
constexpr double kPi = 3.14159265358979323846;

inline int indexOfBus(const mp::Case& mpc, int busId)
{
    std::map<int, int>::const_iterator it = mpc.busIndex.find(busId);
    return (it == mpc.busIndex.end()) ? -1 : it->second;
}
} // anonymous namespace

bool buildYBus(const mp::Case& mpc, YBus& ybus, td::String& errMsg)
{
    const int n = static_cast<int>(mpc.buses.size());
    ybus.n = n;
    ybus.Yii.assign(static_cast<size_t>(n), std::complex<double>(0.0, 0.0));
    ybus.Yij.clear();
    ybus.factorized = false;

    if (n == 0)
    {
        errMsg = "ERROR! No buses to assemble Ybus.";
        return false;
    }
    if (mpc.baseMVA <= 0.0)
    {
        errMsg = "ERROR! Invalid baseMVA for Ybus assembly.";
        return false;
    }

    // --- Branch contributions (Section 6 math) ---
    for (size_t k = 0; k < mpc.branches.size(); ++k)
    {
        const mp::Branch& br = mpc.branches[k];
        int f = indexOfBus(mpc, br.fbus);
        int t = indexOfBus(mpc, br.tbus);
        if (f < 0 || t < 0)
        {
            errMsg = "ERROR! Branch references an unknown bus id.";
            return false;
        }

        // series admittance y = 1/(r + jx); 0 if r = x = 0
        std::complex<double> y(0.0, 0.0);
        if (br.r != 0.0 || br.x != 0.0)
            y = std::complex<double>(1.0, 0.0) / std::complex<double>(br.r, br.x);

        // half of total line charging on each end
        std::complex<double> bsh(0.0, br.b / 2.0);

        // complex tap a = ratio * exp(j*angle); phase shift DEFERRED for v1 (angle treated as 0)
        double ratio = (br.ratio == 0.0) ? 1.0 : br.ratio;
        double angleRad = br.angle * kPi / 180.0; // deferred: br.angle is 0 for v1 inputs
        std::complex<double> a = std::polar(ratio, angleRad);
        std::complex<double> aConj = std::conj(a);

        ybus.Yii[f] += (y + bsh) / (a * aConj);
        ybus.Yii[t] += (y + bsh);
        ybus.Yij[br.fbus][br.tbus] += -y / aConj; // true Ybus off-diagonal (f,t)
        ybus.Yij[br.tbus][br.fbus] += -y / a;     // true Ybus off-diagonal (t,f)
    }

    // --- Bus shunts: Gs, Bs are MW/MVAr at 1 p.u. -> divide by baseMVA ---
    for (size_t i = 0; i < mpc.buses.size(); ++i)
    {
        const mp::Bus& b = mpc.buses[i];
        if (b.Gs != 0.0 || b.Bs != 0.0)
            ybus.Yii[i] += std::complex<double>(b.Gs, b.Bs) / mpc.baseMVA;
    }

    // --- Distinct structural non-zeros: n diagonals + all off-diagonals ---
    int nOff = 0;
    for (std::map<int, std::map<int, std::complex<double> > >::const_iterator it = ybus.Yij.begin();
         it != ybus.Yij.end(); ++it)
        nOff += static_cast<int>(it->second.size());
    const int NZ = n + nOff;

    // --- Assemble into the sparse complex solver and factorize ---
    sparse::CmplxSolverReleaser pSolver(sparse::createCmplxSolver(n, NZ));
    if (pSolver.getPtr() == nullptr)
    {
        errMsg = "ERROR! Cannot create complex sparse solver.";
        return false;
    }
    sparse::CmplxSolver& S = *(pSolver.getPtr());

    for (int i = 0; i < n; ++i)
        S.addTriple(i, i, ybus.Yii[static_cast<size_t>(i)]);

    for (std::map<int, std::map<int, std::complex<double> > >::const_iterator it = ybus.Yij.begin();
         it != ybus.Yij.end(); ++it)
    {
        int i = indexOfBus(mpc, it->first);
        for (std::map<int, std::complex<double> >::const_iterator jt = it->second.begin();
             jt != it->second.end(); ++jt)
        {
            int j = indexOfBus(mpc, jt->first);
            S.addTriple(i, j, jt->second);
        }
    }

    if (!S.factorize())
    {
        const char* le = S.getLastError();
        char buf[256];
        std::snprintf(buf, sizeof(buf), "ERROR! Ybus factorization failed%s%s",
                      (le && *le) ? ": " : "", (le && *le) ? le : "");
        errMsg = buf;
        return false;
    }

    ybus.factorized = true;

    char ok[160];
    std::snprintf(ok, sizeof(ok),
                  "Ybus assembled (%dx%d, %d non-zeros) and factorized successfully.",
                  n, n, NZ);
    errMsg = ok;
    return true;
}

} // namespace yb
