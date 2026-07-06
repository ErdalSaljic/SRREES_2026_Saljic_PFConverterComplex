#pragma once
#include <compiler/Definitions.h>
#include <sc/IPlugin.h>
#include <td/String.h>
#include <functional>

#ifdef MU_WINDOWS
	#ifdef PLUGIN_EXPORTS
	#define PLUGIN_API __declspec(dllexport)
	#else
	#define PLUGIN_API __declspec(dllimport)
	#endif
#else
	#ifdef PLUGIN_EXPORTS
    #define PLUGIN_API __attribute__((visibility("default")))
	#else
    #define PLUGIN_API
	#endif
#endif


using Options = struct _Options
{
    td::String modelName;              // optional; if empty, derived from the input filename
    td::String eps;                    // solver tolerance string for Model[eps=...], e.g. "1e-6"
    td::String reportType = "Solved";  // Header report= value: Solved / All / AllDetails
    bool includeQLimits = true;        // emit cGenReg / Q-limit / PostProc blocks for PV nodes
    bool writeVmodl = true;            // also generate the .vmodl visualization file
};

void onClosedPluginWindow();

// GUI-independent; safe to call from a worker thread. statusMsg gets the result/error
// text; onProgress (may be empty) is called with a fraction 0..1 as work advances;
// onLog (may be empty) is called with human-readable log lines as stages complete.
bool createModel(const td::String& inputFileName, const td::String& outFileName, sc::IPlugin* pIPlugin, const Options& options, td::String& statusMsg, const std::function<void(double)>& onProgress, const std::function<void(const td::String&)>& onLog); //in PFConverterCmplx.cpp
