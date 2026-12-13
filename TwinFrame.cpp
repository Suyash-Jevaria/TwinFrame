// Copyright (C) 2026 Suyash Jevaria
// SPDX-License-Identifier: GPL-3.0-only
#include "desktop.h"
#include "images.h"
#include "app.h"

struct Options {
    int mult=2, monitor=-1, gpu=-1,limit=0;
    bool on=false,list=false,help=false,probe=false,selftest=false,quick=false,steady=false;
    int game=0;
    const wchar_t *a=nullptr,*b=nullptr,*prefix=nullptr;
    static int number(const wchar_t* s) {
        if(!*s) fail(L"Expected a nonnegative integer");
        int value=0;
        while(*s) {
            if(*s<L'0' || *s>L'9' || value>9999) fail(L"Invalid numeric option");
            value=value*10+(*s++-L'0');
        }
        return value;
    }
    Options(int argc,wchar_t** argv) {
        for(int i=1;i<argc;++i) {
            wstring opt=argv[i];
            auto arg=[&]() {
                if(++i>=argc) fail(L"Missing parameter for "+opt);
                return argv[i];
            };
            if(opt==L"--list") list=true;
            else if(opt==L"--monitor") monitor=number(arg());
            else if(opt==L"--mult") mult=number(arg());
            else if(opt==L"--base-limit") limit=number(arg());
            else if(opt==L"--on") on=true;
            else if(opt==L"--low-lag") quick=true;
            else if(opt==L"--steady") steady=true;
            else if(opt==L"--cyberpunk") game=1;
            else if(opt==L"--game") game=3;
            else if(opt==L"--ksp") game=2;
            else if(opt==L"--gpu") gpu=number(arg());
            else if(opt==L"--probe") probe=true;
            else if(opt==L"--test") { a=arg(); b=arg(); prefix=arg(); }
            else if(opt==L"--selftest") { selftest=true; prefix=arg(); }
            else if(opt==L"--help" || opt==L"-h") help=true;
            else fail(L"Unknown argument "+opt+L". See --help.");
        }
        if(mult<2 || mult>4) fail(L"--mult must be 2, 3 or 4");
        if(limit && (limit<10 || limit>500)) fail(L"--base-limit must be 10 to 500, or 0 for automatic");
        if(int(list)+int(probe)+int(selftest)+int(a!=nullptr)+int(on)>1)
            fail(L"Select one operation: --list, --probe, --test, --selftest or --on");
        if(gpu>=0 && (!prefix || monitor>=0)) fail(L"--gpu is only for offline tests without --monitor");
    }
};
int run(int argc,wchar_t** argv) {
    Options o(argc,argv);
    if(o.help) {
        wprintf(L"TwinFrame V1.0 by Suyash Jevaria | GPL-3.0-only | No warranty\nRun without arguments for the control panel.\n"
                L"TwinFrame [--monitor N] [--mult 2|3|4] [--base-limit FPS] [--on] [--steady] [--low-lag] [--game | --cyberpunk | --ksp]\n"
                L"TwinFrame --list\nTwinFrame [--monitor N] --probe\n"
                L"TwinFrame [--gpu N | --monitor N] --test a.png b.png outprefix\n"
                L"TwinFrame [--gpu N | --monitor N] --selftest outprefix\n"
                L"Indices start at 0. Default monitor is primary. Ctrl+Alt+F/M/L/V/H/Q.\n");
        return 0;
    }
    winCheck(SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) ||
        AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(),DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2),
        L"Enable per-monitor DPI awareness v2");
    Displays displays;
    if(argc==1){
        Handle singleton;
        singleton.value=CreateMutexW(nullptr,FALSE,L"Local\\TwinFrameControlPanel2");
        if(singleton.value && GetLastError()==ERROR_ALREADY_EXISTS){
            if(auto w=FindWindowW(L"TwinFrameControlPanel",nullptr)){
                ShowWindow(w,SW_RESTORE);SetForegroundWindow(w);
            }
            return 0;
        }
        Panel panel(displays);
        return panel.open();
    }
    if(o.list) { displays.list(); return 0; }
    const Monitor* monitor=nullptr;
    int index=o.gpu;
    if(index<0) {
        int n=o.monitor<0?displays.primary:o.monitor;
        if(n<0 || size_t(n)>=displays.monitors.size()) fail(L"No such active monitor. Run --list.");
        monitor=&displays.monitors[n];
        index=int(monitor->adapter);
        wprintf(L"Monitor %d  %ls  %ux%u\n",n,monitor->desc.DeviceName,monitor->width(),monitor->height());
    }
    if(size_t(index)>=displays.adapters.size()) fail(L"No such hardware GPU. Run --list.");
    Gpu g(displays.adapters[index]);
    if(o.selftest) selfTest(g,o.prefix);
    else if(o.a) interpolate(g,o.a,o.b,o.prefix);
    else {
        Controls ctrl;ctrl.quick=o.quick;ctrl.mult=o.mult;ctrl.steady=o.steady;ctrl.enabled=o.on;ctrl.source=o.game;
        live(displays,*monitor,g,o.mult,o.on,o.probe,o.limit,&ctrl);
    }
    return 0;
}
int main() {
    int argc=0;
    auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!args) return 1;
    if(argc>1 && !GetConsoleWindow() && !GetStdHandle(STD_OUTPUT_HANDLE)){
        if(!AttachConsole(ATTACH_PARENT_PROCESS))AllocConsole();
        freopen("CONOUT$","w",stdout);freopen("CONOUT$","w",stderr);
    }
    HRESULT co=RoInitialize(RO_INIT_MULTITHREADED);
    int result=1;
    try {
        check(co,L"Initialize COM");
        result=run(argc,args);
    } catch(const Failure& e) {
        if(argc==1)MessageBoxW(nullptr,explain(e).c_str(),L"TwinFrame",MB_OK|MB_ICONERROR);
        wchar_t msg[512]{};
        if(e.code!=E_FAIL)
            FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,nullptr,
                DWORD(e.code),0,msg,512,nullptr);
        fwprintf(stderr,L"ERROR: %ls (0x%08lX) %ls\n",e.message.c_str(),DWORD(e.code),msg);
    } catch(const std::exception& e) {
        fprintf(stderr,"ERROR: %s\n",e.what());
    }
    LocalFree(args);
    if(SUCCEEDED(co)) RoUninitialize();
    return result;
}
