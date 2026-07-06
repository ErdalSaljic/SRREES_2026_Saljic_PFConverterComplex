#include "PFConverterCmplx.h"
#include <sc/IPlugin.h>
#include "WindowPlugin.h"
#include "MatpowerCase.h"
#include "YBus.h"
#include "DmodlWriter.h"
#include <fo/FileOperations.h>
#include <td/MutableString.h>
#include <mu/ScopedCLocale.h>

class Plugin : public sc::IPlugin
{
    MemoryArchiveContainer _outArchives;
    WindowPlugin* _pWnd = nullptr;
public:
    Plugin()
    {
        //dont change this
        for (size_t i=0; i< size_t(ArchType::NA); ++i)
            _outArchives[i] = nullptr;
    }

    void show(gui::Window* parentWnd, MemoryArchiveContainer& archives, td::UINT4 wndID, const sc::IPlugin::Cleaner& cleaner, const sc::IPlugin::CallBack& onComplete) override final
    {
        //dont change this
        for (size_t i=0; i< size_t(ArchType::NA); ++i)
            _outArchives[i] = archives[i];

        if (_pWnd)
            _pWnd->setFocus();
        else
        {
            _pWnd = new WindowPlugin(parentWnd, this, onComplete, cleaner, wndID);
            _pWnd->open();
        }
    }

    td::String getMenuName() const override final
    {
        return "PFConverter Complex";
    }

    arch::MemoryOut* getArchive(sc::IPlugin::ArchType type) override final
    {
        //dont change this
        auto iType = size_t(type);
        if (iType >= getMaxSupportedArchiveParts())
            return nullptr;

        return _outArchives[size_t(type)];
    }

    MemoryArchiveContainer& getArchives() override final
    {
        //dont change this
        return _outArchives;
    }

    td::String getOutFileName() const override final
    {
        //dont change this
        assert(_pWnd);
        return _pWnd->getOutFileName();
    }

    size_t getMaxSupportedArchiveParts() const override final
    {
        return size_t(ArchType::NA); //don't change this
    }

    ModelType getModelType() const override final
    {
        //Power flow is a nonlinear algebraic system
        return ModelType::NL;
    }

    void onClosedPluginWindow()
    {
        //dont change this
        _pWnd = nullptr;
    }

};

static Plugin s_plugin;

void onClosedPluginWindow()
{
    s_plugin.onClosedPluginWindow();
}

//Plugin requires extern C
extern "C"
{

PLUGIN_API sc::IPlugin* getPluginInterface()
{
    return &s_plugin;
}
}

// Converter pipeline: MATPOWER .m  ->  dTwin .dmodl (complex coordinates).
//   1) parse the case            (MatpowerCase)
//   2) assemble + factorize Ybus  (YBus, sparse complex)
//   3) emit the .dmodl text       (DmodlWriter, Decision A)
// The .vmodl visualization is written in Part 5.
// GUI-independent (no gui:: types) so it is safe to run in a worker thread. The
// caller passes a plain td::String for the status message and an onProgress callback
// (fraction 0..1) which the worker forwards to the GUI thread via asyncCall.
bool createModel(const td::String& inputFileName, const td::String& outFileName, sc::IPlugin* pIPlugin, const Options& options, td::String& statusMsg, const std::function<void(double)>& onProgress, const std::function<void(const td::String&)>& onLog)
{
    mu::ScopedCLocale scopedLocale; // '.' as decimal separator on all locales

    auto log = [&onLog](const td::String& line) { if (onLog) onLog(line); };
    if (onProgress) onProgress(0.0);

    // 1) Parse the MATPOWER case.
    {
        td::MutableString l; l.appendFormat("Parsing %s ...", fo::getFilename(inputFileName).c_str());
        td::String s; s = l.c_str(); log(s);
    }
    mp::Case mpc;
    td::String msg;
    if (!mp::parseCase(inputFileName, mpc, msg))
    {
        statusMsg = msg;
        return false;
    }
    log(msg); // parse summary (bus/gen/branch counts)
    if (onProgress) onProgress(0.15);

    // 2) Assemble + factorize the sparse complex Ybus (validates non-singularity).
    yb::YBus ybus;
    if (!yb::buildYBus(mpc, ybus, msg))
    {
        statusMsg = msg;
        return false;
    }
    log(msg); // Y-bus assembly + factorization summary
    if (onProgress) onProgress(0.5);

    // 3) Model name: GUI override, otherwise derived from the input filename.
    td::String modelName = options.modelName;
    if (modelName.isEmpty())
    {
        td::String caseName = fo::getFileNameWithoutExtension(inputFileName);
        td::MutableString m;
        m.appendFormat("Power Flow for %s", caseName.c_str());
        modelName = m.c_str();
    }

    // 4) Build the .dmodl text. writeDmodl reports its own 0..1 progress, mapped
    //    here into the [0.5, 0.9] slice of the overall conversion.
    { td::String s; s = "Writing .dmodl ..."; log(s); }
    td::MutableString dmodl;
    dmodl.reserve(8192);
    auto dmodlProgress = [&onProgress](double w) { if (onProgress) onProgress(0.5 + 0.4 * w); };
    if (!dm::writeDmodl(mpc, ybus, modelName, options.eps, options.reportType, options.includeQLimits, dmodlProgress, dmodl, msg))
    {
        statusMsg = msg;
        return false;
    }
    if (onProgress) onProgress(0.9);

    // 5) Emit via the DigitalModel archive and write the .dmodl file.
    auto pDigitModel = pIPlugin->getArchive(sc::IPlugin::ArchType::DigitalModel);
    if (pDigitModel == nullptr)
    {
        statusMsg = "ERROR! No DigitalModel archive available.";
        return false;
    }
    auto& memDigitalOut = *pDigitModel;
    memDigitalOut.put(dmodl.c_str(), dmodl.length());

    std::ofstream fDigital;
    if (!fo::createTextFile(fDigital, outFileName))
    {
        statusMsg = "ERROR! Cannot create output .dmodl file!";
        return false;
    }
    memDigitalOut.writeToFile(fDigital);
    fDigital.close();

    // 6) Build the .vmodl visualization and write it via the VisualModel archive
    //    (only if the user left "Generate .vmodl" enabled in the Options tab).
    auto pVisualModel = options.writeVmodl ? pIPlugin->getArchive(sc::IPlugin::ArchType::VisualModel) : nullptr;
    if (pVisualModel != nullptr)
    {
        { td::String s; s = "Writing .vmodl ..."; log(s); }
        td::MutableString vmodl;
        vmodl.reserve(2048);
        if (!dm::writeVmodl(mpc, modelName, vmodl, msg))
        {
            statusMsg = msg;
            return false;
        }
        auto& memVisualOut = *pVisualModel;
        memVisualOut.put(vmodl.c_str(), vmodl.length());

        td::String vmodlFileName = fo::replaceFileExtension<false>(outFileName, ".vmodl");
        std::ofstream fVisual;
        if (!fo::createTextFile(fVisual, vmodlFileName))
        {
            statusMsg = "ERROR! Cannot create output .vmodl file!";
            return false;
        }
        memVisualOut.writeToFile(fVisual);
        fVisual.close();
    }

    td::MutableString ok;
    ok.appendFormat("Converted %s: %lu buses, %lu gens, %lu branches.",
                    fo::getFilename(inputFileName).c_str(),
                    (unsigned long)mpc.buses.size(),
                    (unsigned long)mpc.gens.size(),
                    (unsigned long)mpc.branches.size());
    statusMsg = ok.c_str();
    log(statusMsg); // final "Converted ..." line
    if (onProgress) onProgress(1.0);
    return true;
}
