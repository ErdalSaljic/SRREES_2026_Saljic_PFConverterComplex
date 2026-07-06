//
//  Created by Izudin Dzafic on 28/07/2020.
//  Copyright © 2020 IDz. All rights reserved.
//
#pragma once
#include <gui/View.h>
#include <gui/Label.h>
#include <gui/Button.h>
#include <gui/LineEdit.h>
#include <gui/TextEdit.h>
#include <gui/HorizontalLayout.h>
#include <gui/GridLayout.h>
#include <gui/GridComposer.h>
#include <fo/FileOperations.h>
#include <gui/FileDialog.h>
#include <gui/ProgressIndicator.h>
#include "ViewOptions.h"
#include "DialogHelp.h"
#include <thread>
#include <mutex>
#include <vector>

class ViewConv : public gui::View
{
private:
protected:
    sc::IPlugin* _pIPlugin;
    sc::IPlugin::CallBack _onComplete;
    ViewOptions* _pViewOptions = nullptr;
    
    gui::Label _lblFnIn;
    gui::LineEdit _editFnIn;
    gui::Label _lblFnOut;
    gui::LineEdit _editFnOut;
    gui::Label _lblStatus;
    gui::LineEdit _editStatus;
    gui::Button _btnSelectInFn;
    gui::Button _btnSelectOutFn;
    gui::TextEdit _te;
    gui::Button _btnInfo;;
    gui::Button _btnConvert;
    gui::Button _btnHelp;
    
    gui::HorizontalLayout _hlButtons;
    gui::GridLayout _gl;

    td::UINT4 _wndID;

    // --- Threaded conversion + real-time progress bar ---
    gui::ProgressIndicator _progress;   // updated ONLY in the main thread
    std::thread _thread;                // worker thread running the conversion
    gui::AsyncFn _asyncUpdatePB;        // main-thread call: refresh the bar
    gui::AsyncFn _asyncOnDone;          // main-thread call: finish/close
    double _currProgress = 0.0;         // 0..1, shared worker->main
    bool _converting = false;           // true while the worker runs
    bool _convOk = false;               // worker result
    td::String _convMsg;                // worker status/error text
    td::String _inFile;                 // snapshot of inputs for the worker
    td::String _outFile;
    Options _opts;

    // Real-time log: worker enqueues lines, main thread drains them into _te.
    std::vector<td::String> _pendingLogs;
    std::mutex _logMx;
    gui::AsyncFn _asyncAppendLog;
protected:
    void handleUserActions()
    {
        //Info btn click
        _btnInfo.onClick([this]{
            td::String fileName = _editFnIn.getText();
            if (!fo::fileExists(fileName))
            {
                _editStatus = "ERROR! File doesn't exist!";
                return;
            }
            td::String content;
            if (!fo::loadBinaryFile(fileName, content))
            {
                _editStatus = "ERROR! Cannot load the file content!";
                return;
            }
            _editStatus = "INFO! Content ok!";
            _te.setText(content);
        });

        //Help btn click -> open the help window (reuse it if already open)
        _btnHelp.onClick([this]{
            gui::Window* pWnd = getParentWindow();
            if (pWnd == nullptr)
                return;
            gui::Window* pExisting = pWnd->getAttachedWindow(_wndID + 3000);
            if (pExisting != nullptr)
            {
                pExisting->setFocus();
                return;
            }
            DialogHelp* pDlg = new DialogHelp(pWnd, _wndID + 3000);
            pDlg->keepOnTopOfParent();
            pDlg->open();
        });


        //Select input filen name button click
        _btnSelectInFn.onClick([this]{
            gui::OpenFileDialog::show(this, tr("Open MATPOWER case"), "*.m", _wndID + 1000, [this](gui::FileDialog* pDlg)
            {
                  auto status = pDlg->getStatus();
                  if (status == gui::FileDialog::Status::OK)
                  {
                      td::String fileName = pDlg->getFileName();
                      if (fileName.isEmpty())
                          return;
                      _editFnIn = fileName;
                      _editFnIn.setFocus();
                  }
            });
        });
        
        //Select input filen name button click
        _btnSelectOutFn.onClick([this]{
            gui::SaveFileDialog::show(this, tr("Create .dmodl"), "*.dmodl", _wndID + 2000, [this](gui::FileDialog* pDlg)
            {
                  auto status = pDlg->getStatus();
                  if (status == gui::FileDialog::Status::OK)
                  {
                      td::String fileName = pDlg->getFileName();
                      if (fileName.isEmpty())
                          return;
                      _editFnOut = fileName;
                      _editFnOut.setFocus();
                  }
            });
        });
        
        //convert button click -> run the conversion in a WORKER THREAD; the progress
        //bar is refreshed from the MAIN thread via asyncCall (see doConversion below).
        _btnConvert.onClick([this]{
            if (_converting)
                return; // a conversion is already running
            td::String inputFileName = _editFnIn.getText();
            if (inputFileName.isEmpty())
            {
                _editStatus = "ERROR! Empty input file name";
                return;
            }
            if (!fo::fileExists(inputFileName))
            {
                _editStatus = "ERROR! Input file name doesn't exist";
                return;
            }
            td::String outFileName = _editFnOut.getText();
            if (outFileName.isEmpty())
            {
                _editStatus = "ERROR! Empty output file name";
                return;
            }

            // Snapshot everything the worker needs; the worker must NOT touch widgets.
            _inFile = inputFileName;
            _outFile = outFileName;
            _opts = _pViewOptions->getOptions();
            _convMsg = "";
            _currProgress = 0.0;
            _progress.setValue(0.0);
            _te.clean(); // clear the log area for this run
            _editStatus = "Converting...";
            _btnConvert.setTitle(tr("Converting..."));
            _converting = true;

            if (_thread.joinable())
                _thread.join(); // reap a previous (already finished) run
            _thread = std::thread(&ViewConv::doConversion, this);
        });
    }

    // Runs in the MAIN thread (posted via asyncCall): refresh the progress bar.
    void updateProgress()
    {
        _progress.setValue(_currProgress); // _currProgress already in [0,1]
    }

    // Runs in the WORKER thread: performs the whole conversion and forwards progress
    // to the main thread. Touches NO gui widget directly (only via asyncCall).
    void doConversion()
    {
        _convOk = createModel(_inFile, _outFile, _pIPlugin, _opts, _convMsg,
            [this](double frac)
            {
                _currProgress = frac;
                asyncCall(&_asyncUpdatePB); // refresh the bar in the main thread
            },
            [this](const td::String& line)
            {
                {
                    std::lock_guard<std::mutex> lock(_logMx);
                    _pendingLogs.push_back(line);
                }
                asyncCall(&_asyncAppendLog); // drain into _te in the main thread
            });
        asyncCall(&_asyncOnDone); // finish in the main thread
    }

    // Runs in the MAIN thread (posted via asyncCall): drain queued log lines into _te.
    void appendLog()
    {
        std::vector<td::String> lines;
        {
            std::lock_guard<std::mutex> lock(_logMx);
            lines.swap(_pendingLogs);
        }
        for (size_t i = 0; i < lines.size(); ++i)
        {
            _te.appendString(lines[i]);
            _te.appendString("\n");
        }
    }

    // Runs in the MAIN thread (posted via asyncCall) once the worker is done.
    void onConversionDone()
    {
        if (_thread.joinable())
            _thread.join();
        _converting = false;
        _btnConvert.setTitle(tr("Convert"));
        _editStatus = _convMsg;
        if (_convOk)
        {
            _currProgress = 1.0;
            _progress.setValue(1.0);
            _onComplete(_pIPlugin);
            gui::Window* pWnd = getParentWindow();
            pWnd->close();
            onClosedPluginWindow();
        }
    }
    ViewConv() = delete;
public:
    ViewConv(sc::IPlugin* pIPlugin, const sc::IPlugin::CallBack& onComplete)
    : _pIPlugin(pIPlugin)
    , _onComplete(onComplete)
    , _lblFnIn(tr("In File Name:"))
    , _lblFnOut(tr("Out File Name:"))
    , _lblStatus(tr("Status:"))
    , _btnSelectInFn("…")
    , _btnSelectOutFn("…")
    , _btnInfo(tr("Info"))
    , _btnConvert(tr("Convert"))
    , _btnHelp(tr("Help"))
    , _hlButtons(4)
    , _gl(6,3)
    , _wndID(0)
    , _progress(gui::DataCtrl::Orientation::Horizontal, true)
    , _asyncUpdatePB([this]{ updateProgress(); })
    , _asyncOnDone([this]{ onConversionDone(); })
    , _asyncAppendLog([this]{ appendLog(); })
    {
        assert(_pIPlugin);
        _editStatus.setAsReadOnly();
        _te.setAsReadOnly();
        _editFnIn.setToolTip(tr("Enter the MATPOWER .m case file path"));
        gui::GridComposer gc(_gl);
        gc.appendRow(_lblFnIn) << _editFnIn << _btnSelectInFn;
        gc.appendRow(_lblFnOut) << _editFnOut << _btnSelectOutFn;
        gc.appendRow(_lblStatus); gc.appendCol(_editStatus, 0);
        gc.appendRow(_te, 0); //0:span to end
        gc.appendRow(_progress, 0); //0:span to end -- real-time progress bar
        _hlButtons.appendSpacer() << _btnHelp << _btnInfo << _btnConvert;
        gc.appendRow(_hlButtons, 0); //0:span to end

        setLayout(&_gl);

        handleUserActions();
    }

    ~ViewConv()
    {
        if (_thread.joinable())
            _thread.join();
    }

    bool isConverting() const
    {
        return _converting;
    }
    
    void setOptions(ViewOptions* pViewOptions)
    {
        _pViewOptions = pViewOptions;
    }
    
    td::String getOutFileName() const
    {
        td::String strOutFn = _editFnOut.getText();
        return strOutFn;
    }
    
};
