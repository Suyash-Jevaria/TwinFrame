// Copyright (C) 2026 Suyash Jevaria
// SPDX-License-Identifier: GPL-3.0-only
// Hardware test. Own synthetic source outside the virtual desktop. Output window
// stays hidden. No user applications, desktop images or global hotkeys are used.
#include "desktop.h"
#include <thread>
#include <cstdio>
struct PatternWindow{
    Window w;
    ComPtr<IDXGISwapChain1> swap;
    ComPtr<ID3D11Texture2D> buffer;
    Texture scene;
    Gpu& gpu;UINT width,height;
    PatternWindow(Displays& d,Gpu& g,UINT x,UINT y):gpu(g),width(x),height(y){
        HWND hwnd=w.hwnd=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"TwinFrame test surface",WS_POPUP,
            GetSystemMetrics(SM_XVIRTUALSCREEN)-int(x)-256,GetSystemMetrics(SM_YVIRTUALSCREEN)-int(y)-256,x,y,
            nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        winCheck(hwnd!=nullptr,L"Isolated source window");
        SetWindowPos(hwnd,HWND_BOTTOM,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Width=x;sd.Height=y;sd.Format=BGRA;sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount=2;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        check(d.factory->CreateSwapChainForHwnd(g.dev.Get(),hwnd,&sd,nullptr,nullptr,&swap),L"Synthetic source swap");
        check(swap->GetBuffer(0,IID_PPV_ARGS(&buffer)),L"Source back buffer");
        scene=g.make(x+512,y,BGRA,false);
        vector<UINT> data(size_t(x+512)*y);
        for(UINT j=0;j<y;j++) for(UINT i=0;i<x+512;i++){
            UINT v=(i/11u)*0x85ebca6bu^(j/17u)*0xc2b2ae35u;v=(v^(v>>16))*0x7feb352du;
            data[j*(x+512)+i]=(v^(v>>15))|0xff000000u;
        }
        gpu.ctx->UpdateSubresource(scene.tex.Get(),0,nullptr,data.data(),(x+512)*4,0);
    }
    void draw(UINT i){
        UINT xx=(i*13u)%1024; if(xx>512)xx=1024-xx;
        D3D11_BOX box{xx,0,0,width+xx,height,1};
        gpu.ctx->CopySubresourceRegion(buffer.Get(),0,0,0,0,scene.tex.Get(),0,&box);
        check(swap->Present(0,0),L"Present test source");
    }
};
int main(int argc,char** argv){
try{
    check(RoInitialize(RO_INIT_MULTITHREADED),L"WinRT");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Displays d;auto mon=d.monitors.at(d.primary);
    int source=int(mon.adapter);for(int i=0;i<int(d.adapters.size());++i)if(d.adapters[i].name.find(L"2060")!=wstring::npos)source=i;
    Gpu src(d.adapters[source]);PatternWindow window(d,src,mon.width(),mon.height());
    TimerResolution precision;
    Controls c;c.steady=argc<2 || atoi(argv[1])!=0;c.mult=argc>2?atoi(argv[2]):2;c.enabled=true;
    c.quick=argc>1 && atoi(argv[1])==2;
    c.testSource=window.w.hwnd;c.seconds=argc>3?atoi(argv[3]):12;
    int cap=argc>4?atoi(argv[4]):45;
    int jitter=argc>5?atoi(argv[5]):0;
    std::atomic<bool> done=false;
    std::exception_ptr error;
    std::thread render([&](){
        try{
            check(RoInitialize(RO_INIT_MULTITHREADED),L"WinRT worker");
            Displays display;auto monitor=display.monitors.at(display.primary);
            {Gpu g(display.adapters.at(monitor.adapter));live(display,monitor,g,c.mult,true,false,cap,&c);}
            RoUninitialize();
        }catch(...){error=std::current_exception();}
        done=true;
    });
    int sent=0;LONGLONG start=counter(); auto freq=frequency();
    try{
        while(!done){
            MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
            LONGLONG due=start+sent*freq/cap+(jitter?((sent*37)%9-4)*freq/1000:0);
            if(counter()<due) {Sleep(1);continue;}
            window.draw(sent++);
            if(counter()-start>freq*(c.seconds+20))c.stop=true;
        }
    }catch(...){c.stop=true;render.join();throw;}
    render.join();if(error)std::rethrow_exception(error);
    if(c.samples.size()<60)fail(L"Insufficient presentations");
    vector<double> gaps;int onTime=0;double elapsed=0;
    double ideal=1000./cap/c.mult;
    for(size_t i=41;i<c.samples.size();++i){
        double v=1000.*(c.samples[i]-c.samples[i-1])/freq;
        elapsed+=v;gaps.push_back(v);
        if(fabs(v-ideal)<2.8)++onTime;
    }
    std::sort(gaps.begin(),gaps.end());
    auto& ages=c.realAge;
    if(ages.empty())fail(L"No real frame submissions");
    std::sort(ages.begin(),ages.end());
    wprintf(L"Capture to real Present return: median %.2f ms, P95 %.2f ms (%zu real frames)\n",
        ages[ages.size()/2]*1000./freq,ages[ages.size()*95/100]*1000./freq,ages.size());
    wprintf(L"RESULT mode=%ls source=%d multiplier=%d jitter=%d samples=%zu rate=%.2f median=%.2fms p95=%.2fms p99=%.2fms within2.8ms=%.2f%%\n",
        c.quick?L"quick":c.steady?L"steady":L"adaptive",cap,int(c.mult),jitter,gaps.size(),1000*gaps.size()/elapsed,gaps[gaps.size()/2],
        gaps[gaps.size()*95/100],gaps[gaps.size()*99/100],100.*onTime/gaps.size());
}catch(Failure f){fwprintf(stderr,L"%ls %lx\n",f.message.c_str(),f.code);return 1;}
return 0;}
