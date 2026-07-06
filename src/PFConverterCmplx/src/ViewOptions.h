#pragma once
#include <gui/View.h>
#include <gui/Label.h>
#include <gui/LineEdit.h>
#include <gui/CheckBox.h>
#include <gui/ComboBox.h>
#include <gui/GridLayout.h>
#include <gui/GridComposer.h>
#include "PFConverterCmplx.h"

class ViewOptions : public gui::View
{
private:
protected:
    gui::Label _lblName;
    gui::LineEdit _editName;
    gui::Label _lblEps;
    gui::LineEdit _editEps;
    gui::Label _lblReport;
    gui::ComboBox _cmbReport;
    gui::CheckBox _chkQLimits;
    gui::CheckBox _chkVmodl;
    gui::GridLayout _gl;
    Options _options;

public:
    ViewOptions()
    : _lblName(tr("Model name:"))
    , _lblEps(tr("Solver eps:"))
    , _lblReport(tr("Report type:"))
    , _chkQLimits(tr("Include Q-limits (generator reactive limits)"))
    , _chkVmodl(tr("Generate .vmodl (visualization)"))
    , _gl(5, 2)
    {
        _editName.setToolTip(tr("Leave empty to derive the name from the input file."));
        _editEps = "1e-6";

        _cmbReport.setToolTip(tr("How much the dTwin solver reports (Header report=)."));
        _cmbReport.addItem("Solved");      // index 0: only the final solved solution
        _cmbReport.addItem("All");         // solved + unsolved cases with iterations
        _cmbReport.addItem("AllDetails");  // All + initial values / debug info
        _cmbReport.selectIndex(0);

        _chkQLimits.setToolTip(tr("Emit generator reactive-power limit blocks (cGenReg / Q min-max / PostProc)."));
        _chkQLimits.setChecked(true);
        _chkVmodl.setToolTip(tr("Also write the .vmodl file that plots bus voltage magnitudes."));
        _chkVmodl.setChecked(true);

        gui::GridComposer gc(_gl);
        gc.appendRow(_lblName); gc.appendCol(_editName, 0);
        gc.appendRow(_lblEps) << _editEps;
        gc.appendRow(_lblReport) << _cmbReport;
        gc.appendRow(_chkQLimits, 0); // 0: span to end
        gc.appendRow(_chkVmodl, 0);   // 0: span to end

        setLayout(&_gl);
    }

    const Options& getOptions()
    {
        _options.modelName = _editName.getText();
        _options.eps = _editEps.getText();
        _options.reportType = _cmbReport.getSelectedText();
        _options.includeQLimits = _chkQLimits.isChecked();
        _options.writeVmodl = _chkVmodl.isChecked();
        return _options;
    }

};
