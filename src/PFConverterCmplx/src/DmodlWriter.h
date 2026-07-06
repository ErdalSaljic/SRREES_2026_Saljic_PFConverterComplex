#pragma once
// .dmodl writer for the PFConverterCmplx plugin.
// Part 4 of the implementation plan (Decision A): emit a dTwin power-flow model in
// COMPLEX coordinates that matches the repo target PF_IEEE_9.dmodl style, deferring
// the Q-limit / cGenReg / PostProc machinery for v1.
//
// Builds the model text into a td::MutableString; the caller (createModel) puts it
// into the DigitalModel archive and writes the .dmodl file. GUI-independent.
//
// Cross-platform: only td::String/MutableString, std::complex, std::map. No
// platform-specific code or paths.

#include "MatpowerCase.h"
#include "YBus.h"

#include <td/String.h>
#include <td/MutableString.h>
#include <functional>

namespace dm
{

// Emit the complex power-flow .dmodl text for mpc + ybus into out.
// modelName goes into Model[name="..."]; eps is the solver tolerance string
// (e.g. "1e-6"); reportType is the Header report= value (Solved/All/AllDetails);
// includeQLimits toggles the generator reactive-limit blocks (cGenReg / Q-limit /
// PostProc). Returns false and sets errMsg on failure.
bool writeDmodl(const mp::Case& mpc, const yb::YBus& ybus,
                const td::String& modelName, const td::String& eps,
                const td::String& reportType, bool includeQLimits,
                const std::function<void(double)>& onProgress,
                td::MutableString& out, td::String& errMsg);

// Emit a minimal .vmodl that plots each bus voltage magnitude abs(V_k) per
// iteration (mirrors the repo's complex-PF .vmodl style). Returns false and sets
// errMsg on failure.
bool writeVmodl(const mp::Case& mpc, const td::String& modelName,
                td::MutableString& out, td::String& errMsg);

} // namespace dm
