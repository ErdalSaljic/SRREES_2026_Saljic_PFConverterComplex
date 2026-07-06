#pragma once
// MATPOWER (.m) case parser for the PFConverterCmplx plugin.
// Part 2 of the implementation plan: parse mpc.baseMVA/bus/gen/branch into
// portable structs using td::String + fo:: file I/O, with a self-contained
// recursive-descent evaluator for MATPOWER scalar expressions (no eval()).
//
// Cross-platform: uses only td::String, fo::, and standard C++ (no <windows.h>,
// no POSIX-only calls, no platform-specific paths). Match exact filename case.

#include <td/String.h>
#include <vector>
#include <map>

namespace mp
{

// MATPOWER bus types (column 2 of mpc.bus).
enum BusType { PQ = 1, PV = 2, SLACK = 3 };

struct Bus
{
    int    id   = 0;     // bus_i  (col 0)
    int    type = PQ;    // type   (col 1); a PV bus with no in-service gen is demoted to PQ
    double Pd   = 0.0;   // real power demand    [MW]   (col 2)
    double Qd   = 0.0;   // reactive power demand [MVAr] (col 3)
    double Gs   = 0.0;   // shunt conductance (col 4)
    double Bs   = 0.0;   // shunt susceptance (col 5)
    double Vm   = 1.0;   // voltage magnitude [p.u.] (col 7)
    double Va   = 0.0;   // voltage angle [degrees]  (col 8)
};

struct Gen
{
    int    busId = 0;    // parent bus id (col 0)
    double Pg    = 0.0;  // real power output    [MW]   (col 1)
    double Qg    = 0.0;  // reactive power output [MVAr] (col 2)
    double Qmax  = 0.0;  // max reactive output (col 3) -- kept for deferred Q-limits
    double Qmin  = 0.0;  // min reactive output (col 4) -- kept for deferred Q-limits
    double Vg    = 1.0;  // voltage setpoint [p.u.] (col 5)
    double mBase = 100.0;// machine MVA base (col 6)
    double Pmax  = 0.0;  // (col 8)
    double Pmin  = 0.0;  // (col 9)
};

struct Branch
{
    int    fbus  = 0;    // from bus id (col 0)
    int    tbus  = 0;    // to bus id   (col 1)
    double r     = 0.0;  // series resistance [p.u.] (col 2)
    double x     = 0.0;  // series reactance  [p.u.] (col 3)
    double b     = 0.0;  // total line charging susceptance [p.u.] (col 4)
    double ratio = 1.0;  // transformer off-nominal tap ratio (col 8); 0 in file -> 1.0
    double angle = 0.0;  // transformer phase shift [degrees] (col 9); deferred for v1
};

// Parsed MATPOWER case. gens/branches hold IN-SERVICE rows only.
struct Case
{
    double baseMVA = 0.0;
    std::vector<Bus>    buses;
    std::vector<Gen>    gens;      // in-service generators only
    std::vector<Branch> branches;  // in-service branches only

    std::map<int, int>              busIndex;   // bus id -> index into buses
    std::map<int, std::vector<int>> gensByBus;  // bus id -> indices into gens

    int slackCount = 0;
};

// Evaluate a MATPOWER scalar expression such as "50/3", "12/sqrt(3)", "2^3",
// "(1+sqrt(5))/2", "Inf". Empty/blank -> 0.0. Best-effort: never throws.
double evaluateExpr(const td::String& expr);

// Parse a MATPOWER .m case file into mpc. On failure returns false and writes a
// message to errMsg; on success returns true and writes a short summary. The
// parser is GUI-independent (callers map errMsg onto their status widget).
bool parseCase(const td::String& fileName, Case& mpc, td::String& errMsg);

} // namespace mp
