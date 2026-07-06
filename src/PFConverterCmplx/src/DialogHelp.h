//
//  Help dialog for the PFConverterCmplx plugin.
//  Opens a separate window explaining what the converter does, how to use it,
//  which options mean what, and which features are supported/deferred.
//
//  Cross-platform: uses only gui:: widgets + td::String (no platform-specific code,
//  no custom font names so it renders on Windows/macOS/Linux).
//
#pragma once
#include <gui/Dialog.h>
#include <gui/View.h>
#include <gui/TextEdit.h>
#include <gui/GridLayout.h>
#include <gui/GridComposer.h>

// Content view: a single read-only, multi-line text area with the help text.
class ViewHelp : public gui::View
{
protected:
    gui::TextEdit  _te;
    gui::GridLayout _gl;

    static td::String helpText()
    {
        td::String s;
        s = R"HELP(PFConverter Complex  (MATPOWER -> PF complex)
==================================================

WHAT IT DOES
    Reads a MATPOWER power-flow case (.m) and GENERATES a dTwin power-flow
    model in COMPLEX coordinates (.dmodl), plus a matching visualization
    file (.vmodl). This plugin only WRITES the model; dTwin SOLVES it after
    you open the .dmodl and press Solve.

HOW TO USE
    1. Converter tab: pick the input MATPOWER file (.m) with the "..." button
       (or type its path).
    2. Type the output .dmodl path in "Out File Name". NOTE: the Save dialog
       may crash on some systems (known GTK issue) - typing the path is safe.
    3. (Optional) Info shows the raw content of the selected input file.
    4. Press Convert. The Status line reports how many buses / generators /
       branches were converted. The .vmodl is written next to the .dmodl.
    5. Open the .dmodl in dTwin and press Solve.

OPTIONS TAB
    Model name : Name written into the model. Leave empty to derive it from
                 the input file name ("Power Flow for <case>").
    Solver eps : Convergence tolerance written into the model header
                 (default 1e-6). It is stored verbatim (e.g. 1e-6).

WHAT IS SUPPORTED
    - Bus types: PQ, PV, slack (a PV bus with no in-service generator is
      treated as PQ).
    - Branches: series R/X, total line charging B.
    - Bus shunts (Gs, Bs).
    - Transformer off-nominal taps.
    - Multiple generators per bus.
    - Generator reactive-power limits (Q-limits): cGenReg flags, Q injections,
      Q min/max, and a PostProc block that recomputes reactive output.

UNDER THE HOOD
    The nodal admittance matrix (Y-bus) is assembled as a SPARSE COMPLEX
    matrix and factorized to validate that the system is non-singular before
    the model text is written.
)HELP";
        return s;
    }

public:
    ViewHelp()
    : _gl(1, 1)
    {
        _te.setAsReadOnly();
        _te.setFontSize(13.0f);
        _te.setText(helpText());

        gui::GridComposer gc(_gl);
        gc.appendRow(_te, 0); // 0: span to end (fill the view)
        setLayout(&_gl);
    }
};

// Modeless help window with a single Close button.
class DialogHelp : public gui::Dialog
{
protected:
    ViewHelp _viewHelp;

    bool onClick(gui::Dialog::Button::ID /*btnID*/, gui::Button* /*pButton*/) override
    {
        return true; // any button (Close) closes the dialog
    }

public:
    DialogHelp(gui::Frame* pParentFrame, td::UINT4 dlgID = 0)
    : gui::Dialog(pParentFrame,
                  { {gui::Dialog::Button::ID::Close, tr("Close"), gui::Button::Type::Default} },
                  gui::Size(680, 560), dlgID)
    {
        setTitle(tr("Help - PFConverter Complex"));
        setCentralView(&_viewHelp);
    }
};
