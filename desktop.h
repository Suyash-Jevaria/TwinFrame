// Copyright (C) 2026 Suyash Jevaria
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "surfaces.h"
#include "window_capture.h"
#include <atomic>
#include <mmsystem.h>

inline LONGLONG counter(){LARGE_INTEGER v;QueryPerformanceCounter(&v);return v.QuadPart;}
inline LONGLONG frequency(){LARGE_INTEGER v;QueryPerformanceFrequency(&v);return v.QuadPart;}
inline int refreshRate(const Monitor& m){
    DEVMODEW mode{};mode.dmSize=sizeof(mode);
    return EnumDisplaySettingsW(m.desc.DeviceName,ENUM_CURRENT_SETTINGS,&mode) && mode.dmDisplayFrequency>1
        ?int(mode.dmDisplayFrequency):0;
}
struct TimerResolution{
    bool ok=timeBeginPeriod(1)==TIMERR_NOERROR;
    ~TimerResolution(){if(ok)timeEndPeriod(1);}
};
struct Controls {
    // A separate UI thread owns the launcher. Only the render worker touches DXGI.
    enum State { Idle,Starting,Waiting,Running,Paused,Recovering,Ended };
    std::atomic<int> state{Idle},mult{2},captured{0},shown{0},generated{0},p95x10{0},target{0};
    std::atomic<bool> stop{false},enabled{false},hud{true},measured{false};
    std::atomic<ULONGLONG> updated{0};
    int source=0; // 0 desktop, 1 Cyberpunk, 2 Kerbal, 3 explicit hotkey selection
    bool steady=false;
    std::atomic<bool> quick{false};
    vector<LONGLONG> realAge;
    HWND testSource=nullptr;    // isolated benchmark input
    int seconds=0;              // zero in production
    vector<LONGLONG> samples;
    void clearReadings(){
        captured=shown=generated=p95x10=target=0;
        measured=false;updated=0;
    }
};

// Evenly distribute physical display refreshes. At 180 Hz, 45 * 2 gets
// exactly 2 ticks per output. 45 * 3 uses a repeating 1/1/2 sequence.
struct Cadence {
    int hz,carry=0;
    UINT advance(int target){
        if(!target || hz<target || hz>target*4) return 1;
        carry+=hz;
        int n=carry/target;carry%=target;
        return UINT(std::clamp(n,1,4));
    }
};
struct Rolling {
    struct Slice { double dt=0;int in=0,out=0,gen=0,sent=0,interpolated=0;bool valid=false;int gaps[256]{}; };
    Slice slices[6]{};
    int pos=0;
    void add(double dt,int inputs,const Meter& m,bool measured){
        auto& t=slices[pos++%6]; t.dt=dt;t.in=inputs;
        t.out=m.shown;t.gen=m.synth;t.sent=m.out;t.interpolated=m.interpolated;t.valid=measured;
        std::copy_n(m.gaps,256,t.gaps);
    }
    void read(Controls& c,int hz,int cap,bool measured)const{
        double dt=0; int n=0,out=0,g=0,gaps[256]{},total=0;
        for(auto& t:slices){
            if(t.dt && !t.valid)measured=false;
            dt+=t.dt;n+=t.in;out+=t.out;g+=t.gen;
            for(int j=1;j<256;j++){gaps[j]+=t.gaps[j];total+=t.gaps[j];}
        }
        if(dt<=0)return;
        if(!measured){
            out=g=0;
            for(auto& t:slices){out+=t.sent;g+=t.interpolated;}
        }
        int p95=0;
        if(hz && total && measured){
            int q=(total*95+99)/100;
            for(int j=1;j<256;j++)if((q-=gaps[j])<=0){p95=int(std::lround(j*10000.0/hz));break;}
        }
        c.measured=measured;c.p95x10=p95;c.captured=int(std::lround(n/dt));c.shown=int(std::lround(out/dt));
        c.generated=int(std::lround(g/dt));
        c.target=(cap?cap:c.captured.load())*c.mult.load();
        c.updated=GetTickCount64();
    }
};
struct GameWatch {
    HWND last=nullptr;
    DWORD pid=0;
    Handle process;
    HWND match(const Monitor& m,int source){
        HWND window=GetForegroundWindow();
        if(!window || IsIconic(window) || MonitorFromWindow(window,MONITOR_DEFAULTTONULL)!=m.desc.Monitor)return nullptr;
        DWORD id=0;GetWindowThreadProcessId(window,&id);
        if(!id || id==GetCurrentProcessId())return nullptr;
        if(process.value && id!=pid)return nullptr;
        if(source==3 && last && last!=window)return nullptr;
        RECT rect{};POINT origin{};
        if(!GetClientRect(window,&rect) || UINT(rect.right)!=m.width() || UINT(rect.bottom)!=m.height()
           || !ClientToScreen(window,&origin) || origin.x!=m.desc.DesktopCoordinates.left
           || origin.y!=m.desc.DesktopCoordinates.top)return nullptr;
        if(!process.value){
            if(window==GetShellWindow() || window==GetDesktopWindow() || !IsWindowVisible(window))return nullptr;
            Handle candidate;
            candidate.value=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,id);
            wchar_t path[32768];DWORD length=32768;
            if(!candidate.value || !QueryFullProcessImageNameW(candidate.value,0,path,&length))return nullptr;
            const wchar_t* name=wcsrchr(path,L'\\');name=name?name+1:path;
            if(source==1 && _wcsicmp(name,L"Cyberpunk2077.exe"))return nullptr;
            if(source==2 && _wcsicmp(name,L"KSP_x64.exe") && _wcsicmp(name,L"KSP.exe"))return nullptr;
            if(source==3 && (!_wcsicmp(name,L"explorer.exe") || !_wcsicmp(name,L"StartMenuExperienceHost.exe")))return nullptr;
            process.value=std::exchange(candidate.value,nullptr);pid=id;
        }
        last=window;
        return window;
    }
    bool exited()const{return process.value && WaitForSingleObject(process.value,0)==WAIT_OBJECT_0;}
};

// The desktop fallback must reject damage caused by excluded overlays.
// Map with DO_NOT_WAIT; never stall a due output behind an unfinished readback.
struct ChangeCheck {
    Gpu& gpu;
    Texture changes;
    ComPtr<ID3D11Texture2D> result;
    bool busy=false;
    explicit ChangeCheck(Gpu& g):gpu(g),changes(g.make(1,1,DXGI_FORMAT_R32_UINT)){
        D3D11_TEXTURE2D_DESC d{};changes.tex->GetDesc(&d);
        d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        check(g.dev->CreateTexture2D(&d,nullptr,&result),L"Create change check");
    }
    void begin(Pipeline& p,const Texture& frame,bool sample){
        const UINT zero[4]{};
        gpu.ctx->ClearUnorderedAccessViewUint(changes.uav.Get(),zero);
        gpu.run(Compare,{p.w,p.h,128,72,0.f,UINT(sample)},128,72,changes.uav.Get(),p.frames[p.current].rgb,&frame);
        gpu.ctx->CopyResource(result.Get(),changes.tex.Get());
        gpu.ctx->Flush();busy=true;
    }
    int get(){
        D3D11_MAPPED_SUBRESOURCE map{};
        HRESULT hr=gpu.ctx->Map(result.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&map);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING)return -1;
        check(hr,L"Read change check");int count=int(*static_cast<UINT*>(map.pData));
        gpu.ctx->Unmap(result.Get(),0);busy=false;return count;
    }
};

inline void live(Displays& displays,const Monitor& monitor,Gpu& gpu,int mult,bool enabled,bool probe,int limit=0,Controls* ui=nullptr) {
    Controls local;Controls& c=ui?*ui:local;
    if(!ui){c.enabled=enabled;c.mult=mult;}
    const bool test=c.testSource!=nullptr;
    const int hz=refreshRate(monitor);
    const LONGLONG freq=frequency();
    const auto tick=[&](){return counter();};
    const auto step=limit?freq/limit:0;
    Overlay out(displays,monitor,gpu);
    Capture desktop(gpu,monitor);
    Pipeline p(gpu,monitor.width(),monitor.height());
    Hotkeys keys(!test);
    if(probe){
        desktop.open();
        for(int i=0;i<20;i++){
            if(!desktop.acquire(p.input(),100))continue;
            p.commit();
            if(!out.wait(1500))fail(L"No DXGI frame slot");
            p.render(out.target.Get(),1,false);gpu.ctx->Flush();
            wprintf(L"PASS: hotkeys, affinity, desktop duplication, wait and hidden UAV dispatch.\n");return;
        }
        fail(L"No dirty desktop frame. Move a window and retry.");
    }
    TimerResolution timer;
    Handle sleepTimer;
    sleepTimer.value=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
    auto nap=[&](int microseconds){
        if(sleepTimer.value){
            LARGE_INTEGER delay{};delay.QuadPart=-10LL*microseconds;
            if(SetWaitableTimer(sleepTimer.value,&delay,0,nullptr,nullptr,FALSE)){
                WaitForSingleObject(sleepTimer.value,10);return;
            }
        }
        Sleep(1);
    };
    Hud hud(gpu,p.w,p.h);
    GameWatch watch;
    std::unique_ptr<GameCapture> game;
    Texture pending=gpu.make(p.w,p.h,BGRA,false);
    ChangeCheck change(gpu);
    Rolling rolling;
    Meter meter;
    Cadence cadence{hz};
    int k=0,inputs=0,repeats=0,lost=0,m=c.mult.load(),replaced=0;
    bool fast=c.quick,debug=false,active=false,lastEnabled=false;
    LONGLONG prev=0,start=0,next=0,checking=0,report=tick(),retry=0,lastReceived=report;
    const LONGLONG begin=report;
    double period=0;
    auto clear=[&](){
        out.hide();game.reset();desktop.duplication.Reset();p.reset();
        k=inputs=repeats=replaced=0;checking=prev=start=next=0;period=0;cadence.carry=0;
        change.busy=false;meter=Meter{};rolling=Rolling{};c.clearReadings();
        active=false;report=lastReceived=tick();
        hud.refresh(m,debug,0,0,0,0,0,false,false);
    };
    auto accept=[&](LONGLONG stamp){
        if(prev && stamp<=prev)return;
        const auto delta=stamp-prev;
        if(prev && delta>freq/5)p.reset();
        if(prev && delta>0 && delta<freq/5) {
            if(period==0 || delta<period*.4 || delta>period*1.9)period=double(delta);
            else period=.92*period+.08*delta;
        } else period=0;
        if(step)period=double(step);
        if(step && !game)next=std::max(next,stamp)+step;
        if(k)++replaced;
        std::swap(pending,p.input());++inputs;prev=stamp;start=tick();
        p.commit(fast);
        k=fast || p.paired?1:m;
        // Start the expensive motion pass before the swap-chain slot becomes free.
        gpu.ctx->Flush();
    };
    auto poll=[&](DWORD ms){
        if(game){
            auto ts=game->take(pending);
            if(ts){
                lastReceived=tick();
                LONGLONG stamp=llround(double(ts)*(double(freq)/10000000.));
                if(stamp>prev)accept(stamp);
                return true;
            }
            return false;
        }
        if(change.busy){
            int count=change.get();if(count<0)return false;
            if(!count || (step && count<18 && checking-prev<freq/12)){++repeats;return false;}
            accept(checking);return true;
        }
        auto stamp=desktop.acquire(pending,ms);
        if(stamp<=prev)return false;
        lastReceived=tick();
        if(step && next && (stamp<next-step*3/10 || stamp-prev<step/2)){++repeats;return false;}
        if(!p.ready){accept(stamp);return true;}
        checking=stamp;change.begin(p,pending,step!=0);return false;
    };
    wprintf(L"Ctrl+Alt+F toggle | M multiplier | H panel | V tint | Q stop\n");fflush(stdout);
    while(!c.stop){
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)return;
            if(msg.message==WM_HOTKEY){
                switch(msg.wParam){
                case 1:c.enabled=!c.enabled;break;
                case 2:c.mult=c.mult==4?2:c.mult+1;break;
                case 3:debug=!debug;break;
                case 4:return;
                case 5:c.hud=!c.hud;break;
                case 6:c.quick=!c.quick;break;
                }
            }else{TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
        if(test && tick()-begin>freq*c.seconds)return;
        if(c.source && (watch.exited() || (c.source==3 && watch.last && !IsWindow(watch.last)))){c.state=Controls::Ended;return;}
        if(m!=c.mult || lastEnabled!=c.enabled || fast!=c.quick){
            fast=c.quick;
            m=c.mult;lastEnabled=c.enabled;clear();retry=0;
        }
        HWND target=test?c.testSource:c.source&&lastEnabled?watch.match(monitor,c.source):nullptr;
        if(c.source==3 && lastEnabled && !watch.last && !target){
            // Never silently attach to whichever program comes into focus next.
            c.enabled=false;
            MessageBeep(MB_ICONWARNING);
            continue;
        }
        if(!lastEnabled || (c.source && !target)){
            if(active)clear();
            c.state=lastEnabled?Controls::Waiting:Controls::Paused;
            MsgWaitForMultipleObjectsEx(0,nullptr,60,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            continue;
        }
        if(game && target!=game->source)clear();
        if(tick()<retry){c.state=Controls::Recovering;Sleep(25);continue;}
        try{
            if(!active){
                if(target)game=std::make_unique<GameCapture>(gpu,target,p.w,p.h);
                else desktop.open();
                active=true;lastReceived=report=tick();
            }
            auto now=tick();
            if(out.visible || test)meter.sample(out.chain.Get());
            if(game && now-lastReceived>freq*2){
                clear();retry=now+freq/3;
                if(++lost>3)fail(L"No game frames received. Check borderless mode or try Desktop capture.");
                continue;
            }
            if(now-report>=freq/2){
                bool measured=!test && meter.available && (meter.shown>0 || !meter.out);
                rolling.add(double(now-report)/freq,inputs,meter,measured);
                rolling.read(c,hz,limit,measured);
                if(inputs>0)lost=0;
                hud.quick=fast;
                hud.refresh(m,debug,c.captured,c.shown-c.generated,c.generated,c.shown,c.target,measured,true,c.p95x10*.1);
                if(out.visible && !(rolling.pos%2))out.topmost();
                if(!(rolling.pos%2) || test){
                    wchar_t title[128];
                    swprintf_s(title,128,L"TwinFrame x%d | base %d fps -> output %d fps",m,int(c.captured),int(c.shown));
                    if(!test && GetConsoleWindow())SetConsoleTitleW(title);
                    auto& b=meter.spacing;
                    wprintf(L"%ls | inputs=%d presents=%d dxgi=%d gen=%d repeats=%d replaced=%d gaps=%d/%d/%d/%d/%d\n",
                        title,inputs,meter.out,meter.shown,meter.interpolated,repeats,replaced,b[1],b[2],b[3],b[4],b[5]);
                    fflush(stdout);
                }
                inputs=repeats=replaced=0;report=now;meter.next();
            }
            if(!k){
                bool got=poll(game?0:4);
                if(!got && (game || change.busy))nap(game?650:200);
                continue;
            }
            c.state=Controls::Running;
            bool locked=(fast || c.steady) && limit && hz>=m*limit && hz<=4*m*limit;
            if(!locked){
                if(k>1 && poll(0))continue;
                LONGLONG left=start+LONGLONG((k-1)*period/m)-tick();
                if(left>0){nap(int(std::clamp<LONGLONG>(left*1000000/freq,100,1000)));continue;}
            }
            if(!out.wait(1))continue;
            if(!locked && k>1 && poll(0))continue;
            if(c.source && !test && target!=GetForegroundWindow()){clear();continue;}
            const bool generated=fast?k>1:k<m;
            p.render(out.target.Get(),fast?1.f+float(k-1)/m:float(k)/m,debug);
            hud.show=c.hud;hud.draw(out.buffer.Get(),p.w,p.h);
            const UINT sync=locked?cadence.advance(limit*m):1;
            if(out.present(sync,!test)){
                meter.submit(out.chain.Get(),generated);
                if(test){
                    auto end=tick();c.samples.push_back(end);
                    if(!generated && c.samples.size()>40)c.realAge.push_back(end-prev);
                }
            }
            if(fast && k==1){
                // Send the real image before the expensive flow search.
                p.estimate();gpu.ctx->Flush();
                if(!p.paired)k=m;
            }
            if(++k>m)k=0;
        }catch(const Failure& e){
            if(e.code!=DXGI_ERROR_ACCESS_LOST && e.code!=E_ACCESSDENIED &&
               e.code!=DXGI_ERROR_SESSION_DISCONNECTED && e.code!=DXGI_ERROR_NOT_CURRENTLY_AVAILABLE &&
               e.code!=HRESULT(0x80000013L) /* RO_E_CLOSED */) throw;
            clear();retry=tick()+freq/2;
            if(++lost>5)throw;
        }
    }
}
