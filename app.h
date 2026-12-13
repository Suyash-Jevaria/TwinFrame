// Copyright (C) 2026 Suyash Jevaria
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "desktop.h"
#include <dwmapi.h>
#include <thread>

constexpr int VW=556,VH=672;
constexpr UINT WM_FINISHED=WM_APP+19;
inline wstring explain(const Failure& f){
    wchar_t msg[420]{},code[20]{};
    if(f.code!=E_FAIL)FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,DWORD(f.code),0,msg,420,nullptr);
    swprintf_s(code,20,L"  (0x%08lX)",DWORD(f.code));
    return f.message+code+L"\n"+msg;
}
struct Panel {
    enum Button {Source,MonitorPick,Rate,Times2,Times3,Times4,Steady,Adaptive,Quick,HUD,Start,Launch,N};
    RECT hit[N]={{26,225,530,273},{26,287,530,352},{26,399,257,443},
        {278,399,360,443},{363,399,445,443},{448,399,530,443},
        {26,490,116,532},{119,490,215,532},{218,490,312,532},{329,490,530,532},
        {26,555,530,605},{26,614,255,651}};
    HWND hwnd=nullptr;
    Displays& displays;
    int monitor,source=3,rate=45,hot=-1,focus=Start,down=-1;
    int scale=96;
    bool tabbing=false,closing=false;
    Controls control;
    std::thread worker;
    wstring issue;
    bool ended=false;
    static constexpr COLORREF bg=RGB(13,18,25),card=RGB(24,33,44),line=RGB(46,60,74),
        text=RGB(240,245,250),muted=RGB(159,177,195),accent=RGB(147,244,192),ink=RGB(11,41,38),
        hover=RGB(34,47,60),warm=RGB(255,194,124);
    explicit Panel(Displays& d):displays(d),monitor(d.primary){
        if(monitor<0)fail(L"Attach a monitor before starting TwinFrame.");
        control.steady=true;
    }
    ~Panel(){control.stop=true;if(worker.joinable())worker.join();}
    bool armed()const{return worker.joinable();}
    bool locked(int id)const{return armed() && (id==Source || id==MonitorPick || id==Rate || id==Steady || id==Adaptive || id==Quick);}
    int px(int n)const{return MulDiv(n,scale,96);}
    RECT scaled(RECT r)const{return {px(r.left),px(r.top),px(r.right),px(r.bottom)};}
    static const wchar_t* game(int id){return id==3?L"Any game":id==1?L"Cyberpunk 2077":id==2?L"Kerbal Space Program":L"Desktop";}
    void box(HDC dc,RECT rect,COLORREF color,int radius=10){
        auto r=scaled(rect);HBRUSH b=CreateSolidBrush(color);
        auto old=SelectObject(dc,b);auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
        RoundRect(dc,r.left,r.top,r.right,r.bottom,px(radius),px(radius));
        SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(b);
    }
    void label(HDC dc,int x,int y,int w,int h,const wstring& value,int size,COLORREF color,int weight=400,UINT align=DT_LEFT){
        HFONT font=CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        auto old=SelectObject(dc,font);SetTextColor(dc,color);
        RECT r=scaled({x,y,x+w,y+h});
        DrawTextW(dc,value.c_str(),int(value.size()),&r,align|DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
        SelectObject(dc,old);DeleteObject(font);
    }
    void draw(HDC dc){
        SetBkMode(dc,TRANSPARENT);box(dc,{0,0,VW+1,VH+1},bg,0);
        auto& mon=displays.monitors[monitor];
        auto gpu=displays.adapters[mon.adapter].name;
        int hz=refreshRate(mon),factor=control.mult;
        bool running=armed();auto state=control.state.load();
        bool ready=running && state==Controls::Running && control.updated && GetTickCount64()-control.updated<2000;
        auto num=[](int n){return std::to_wstring(n);};
        auto centered=[&](RECT r,const wstring& s,int size,COLORREF col,int wt=600){
            label(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,s,size,col,wt,DT_CENTER);
        };
        auto chip=[&](int id,bool on=false){box(dc,hit[id],on?RGB(36,72,67):hot==id&&!locked(id)?hover:card,14);};
        auto arrow=[&](int id){
            auto r=hit[id];auto pen=CreatePen(PS_SOLID,px(2),locked(id)?line:muted);auto prev=SelectObject(dc,pen);
            int x=r.right-23,y=(r.top+r.bottom)/2;
            MoveToEx(dc,px(x-4),px(y-2),nullptr);LineTo(dc,px(x),px(y+2));LineTo(dc,px(x+5),px(y-3));
            SelectObject(dc,prev);DeleteObject(pen);
        };
        auto icon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,px(44),px(44),LR_SHARED));
        DrawIconEx(dc,px(23),px(17),icon,px(44),px(44),0,nullptr,DI_NORMAL);
        label(dc,74,19,220,37,L"TwinFrame",26,text,650);
        const wchar_t* stateText=!running?(ended?L"Game closed":L"Off"):
            state==Controls::Starting?L"Starting":state==Controls::Waiting?L"Waiting for game":
            state==Controls::Recovering?L"Reconnecting":state==Controls::Paused?(source==3?L"Ready for Ctrl+Alt+F":L"Paused"):
            ready?L"Generating":L"Measuring";
        label(dc,285,19,244,37,stateText,16,running?accent:muted,600,DT_RIGHT);
        box(dc,{26,77,530,179},RGB(20,33,42),20);
        for(int i=0;i<3;i++){
            int origin=42+i*161;
            int n=i==0?control.captured.load():i==1?control.generated.load():control.shown.load();
            label(dc,origin,87,146,24,i==0?L"CAPTURED":i==1?L"GENERATED":
                ready&&!control.measured?L"SUBMITTED":L"OUTPUT",13,muted,650);
            label(dc,origin,107,145,48,ready?num(n):L"\u2014",35,i==2?accent:text,650);
            wstring detail=i==0?L"Input FPS":i==1?L"Frames / sec":rate?num(rate*factor)+L" FPS target":L"Output FPS";
            label(dc,origin,149,143,21,detail,13,muted);
            if(i<2)box(dc,{origin+144,95,origin+145,161},line,0);
        }
        label(dc,27,191,245,28,L"Capture source",15,muted,600);
        label(dc,250,191,279,28,source?L"Pauses when unfocused":L"Entire selected monitor",14,source?muted:warm,400,DT_RIGHT);
        chip(Source);label(dc,40,225,320,48,game(source),18,text,600);
        label(dc,310,225,169,48,source?L"Game window":L"DXGI",14,muted,400,DT_RIGHT);arrow(Source);
        chip(MonitorPick);
        label(dc,40,293,455,25,gpu,17,gpu.find(L"GTX 1660")!=wstring::npos?text:warm,600);
        label(dc,40,318,458,24,L"Display "+num(monitor+1)+L"    \u00b7    "+num(mon.width())+L" \u00d7 "+num(mon.height())+
            L"    \u00b7    "+num(hz)+L" Hz",14,muted);
        if(displays.monitors.size()>1)arrow(MonitorPick);
        label(dc,27,364,230,29,L"In-game FPS cap",15,muted,600);
        label(dc,279,364,248,29,L"Multiplier",15,muted,600);
        chip(Rate);label(dc,40,399,179,43,rate?num(rate)+L" FPS":L"Automatic",17,text,600);arrow(Rate);
        for(int i=2;i<=4;i++){
            int id=Times2+i-2;chip(id,factor==i);
            centered(hit[id],num(i)+L"\u00d7",17,factor==i?accent:text);
        }
        label(dc,27,456,210,27,L"Frame pacing",15,muted,600);
        label(dc,330,456,200,27,L"On-screen display",15,muted,600);
        bool fast=control.quick;
        chip(Steady,control.steady&&!fast);chip(Adaptive,!control.steady&&!fast);chip(Quick,fast);
        centered(hit[Quick],L"Low lag",15,fast?accent:text);
        centered(hit[Steady],L"Steady",15,control.steady&&!fast?accent:text);
        centered(hit[Adaptive],L"Adaptive",15,!control.steady&&!fast?accent:text);
        chip(HUD);label(dc,342,490,123,42,L"FPS panel",16,text,500);
        bool hud=control.hud;
        box(dc,{469,500,512,522},hud?accent:line,22);
        int knob=hud?493:472;box(dc,{knob,503,knob+16,519},hud?ink:text,16);
        box(dc,hit[Start],running?RGB(66,44,43):hot==Start?RGB(179,255,216):accent,18);
        centered(hit[Start],running?L"Stop TwinFrame":source==3?L"Set up game hotkey":L"Start TwinFrame",19,running?warm:ink,700);
        label(dc,27,615,242,30,(source==1 || source==2)?L"Launch game in Steam  \u2197":L"Quick setup guide",15,hot==Launch?text:accent,600);
        label(dc,258,615,271,30,L"Ctrl+Alt+F    Toggle",14,muted,400,DT_RIGHT);
        wstring hint=source?L"Use borderless mode. Match the cap in the game.":L"Desktop mode also captures notifications.";
        if(source==3 && (!running || state==Controls::Paused))hint=L"Focus your borderless game and press Ctrl+Alt+F once ready.";
        else if(rate && hz && rate*factor>hz)hint=L"Target exceeds your refresh rate. Lower the cap or multiplier.";
        else if(ready && control.p95x10>0)hint=L"3-second average    \u00b7    P95 gap "+num(control.p95x10/10)+L"."+num(control.p95x10%10)+L" ms    \u00b7    Ctrl+Alt+H hides the panel";
        else if(running && state==Controls::Waiting)hint=source==3?L"Switch back to the selected game. Stop to pick another.":L"Switch to "+wstring(game(source))+L" on the selected display.";
        else if(rate && control.steady && hz && rate*factor && hz%(rate*factor))hint=L"This rate needs uneven refresh intervals. Try a divisor of "+num(hz)+L" Hz.";
        label(dc,27,643,501,22,hint,13,muted);
        if(tabbing){auto r=scaled(hit[focus]);InflateRect(&r,2,2);DrawFocusRect(dc,&r);}
    }
    void paint(HDC dc){
        HDC mem=CreateCompatibleDC(dc);
        auto bmp=CreateCompatibleBitmap(dc,px(VW),px(VH));auto old=SelectObject(mem,bmp);
        draw(mem);BitBlt(dc,0,0,px(VW),px(VH),mem,0,0,SRCCOPY);
        SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);
    }
    void start(){
        if(armed()){control.stop=true;return;}
        control.stop=false;control.enabled=source!=3;control.source=source;control.clearReadings();
        ended=false;issue.clear();control.state=Controls::Starting;
        const auto selected=displays.monitors[monitor].desc.Monitor;
        const int cap=rate;
        worker=std::thread([this,selected,cap](){
            HRESULT result=RoInitialize(RO_INIT_MULTITHREADED);
            try{
                check(result,L"Initialize WinRT");
                Displays d;
                auto it=std::find_if(d.monitors.begin(),d.monitors.end(),[&](const Monitor& m){return m.desc.Monitor==selected;});
                if(it==d.monitors.end())fail(L"Display layout changed. Please restart TwinFrame.");
                Gpu g(d.adapters[it->adapter]);
                live(d,*it,g,control.mult,true,false,cap,&control);
            }catch(const Failure& f){issue=explain(f);}
            catch(...){issue=L"Could not start the frame generator.";}
            if(SUCCEEDED(result))RoUninitialize();
            PostMessageW(hwnd,WM_FINISHED,0,0);
        });
    }
    void finish(){
        if(armed())worker.join();
        ended=control.state==Controls::Ended;
        control.clearReadings();control.state=Controls::Idle;
        if(closing){DestroyWindow(hwnd);return;}
        if(!issue.empty())MessageBoxW(hwnd,issue.c_str(),L"TwinFrame",MB_OK|MB_ICONERROR);
    }
    int menu(int id,const vector<wstring>& items,int selected){
        auto popup=CreatePopupMenu();
        for(size_t i=0;i<items.size();i++)AppendMenuW(popup,MF_STRING|(int(i)==selected?MF_CHECKED:0),i+1,items[i].c_str());
        POINT p{px(hit[id].left),px(hit[id].bottom)};ClientToScreen(hwnd,&p);
        int option=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,hwnd,nullptr);
        DestroyMenu(popup);return option?option-1:selected;
    }
    void action(int id){
        if(id<0 || locked(id))return;
        if(id==Source)source=3-menu(id,{game(3),game(2),game(1),game(0)},3-source);
        if(id==MonitorPick && displays.monitors.size()>1){
            vector<wstring> choices;
            for(auto& m:displays.monitors)choices.push_back(wstring(m.desc.DeviceName)+L"  "+displays.adapters[m.adapter].name);
            monitor=menu(id,choices,monitor);
        }
        if(id==Rate){
            int list[]={0,24,30,36,40,45,48,50,60,72,75,90,120};vector<wstring> choices;int selected=0;
            for(int n:list){if(n==rate)selected=int(choices.size());choices.push_back(n?std::to_wstring(n)+L" FPS":L"Automatic");}
            rate=list[menu(id,choices,selected)];if(!rate)control.steady=false;
        }
        if(id>=Times2&&id<=Times4)control.mult=id-Times2+2;
        if(id==Steady || id==Adaptive || id==Quick){control.quick=id==Quick;control.steady=id!=Adaptive;if(control.steady && !rate)rate=45;}
        if(id==HUD)control.hud=!control.hud;
        if(id==Start)start();
        if(id==Launch){
            if(source==3 || !source){
                MessageBoxW(hwnd,L"TwinFrame by Suyash Jevaria  |  GPL-3.0-only  |  No warranty\n\n1. Use SDR and borderless mode at display resolution.\n"
                    L"2. Set the same FPS cap here and in the game. Start with 45 FPS, 2x and Steady on a 180 Hz screen.\n"
                    L"Low lag sends real frames first and predicts motion. Use Ctrl+Alt+L to compare. Predictions can distort sudden turns.\n"
                    L"3. For Any game, click Set up game hotkey. Wait for Ready, switch to your game, then press Ctrl+Alt+F.\n\n"
                    L"A beep means the active window did not fit the selected display or was unavailable. Desktop mode starts immediately and captures the entire screen.\n\n"
                    L"Ctrl+Alt+F pauses or resumes. Ctrl+Alt+H hides the FPS panel. Ctrl+Alt+Q stops generation.",
                    L"TwinFrame setup",MB_OK);return;
            }
            auto target=source==1?L"steam://rungameid/1091500":L"steam://rungameid/220200";
            if(INT_PTR(ShellExecuteW(hwnd,L"open",target,nullptr,nullptr,SW_SHOWNORMAL))<=32)
                MessageBoxW(hwnd,L"Open the game from your usual launcher.",L"TwinFrame",MB_OK);
        }
        InvalidateRect(hwnd,nullptr,FALSE);
    }
    int at(LPARAM lp)const{
        POINT p{short(LOWORD(lp)),short(HIWORD(lp))};
        for(int i=0;i<N;i++){auto r=scaled(hit[i]);if(PtInRect(&r,p))return i;}return -1;
    }
    static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
        if(m==WM_NCCREATE){
            auto* self=static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams);
            self->hwnd=w;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        auto* self=reinterpret_cast<Panel*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(!self)return DefWindowProcW(w,m,a,b);
        Panel& p=*self;
        switch(m){
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);p.paint(dc);EndPaint(w,&ps);return 0;}
        case WM_TIMER:if(p.armed()&&!IsIconic(w))InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_MOUSEMOVE:{
            int id=p.at(b);
            if(id!=p.hot){p.hot=id;InvalidateRect(w,nullptr,FALSE);}
            TRACKMOUSEEVENT evt{sizeof(evt),TME_LEAVE,w,0};TrackMouseEvent(&evt);
            SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(id>=0&&!p.locked(id)?32649:32512)));return 0;}
        case WM_MOUSELEAVE:p.hot=-1;InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_LBUTTONDOWN:p.down=p.at(b);p.tabbing=false;SetCapture(w);return 0;
        case WM_LBUTTONUP:{
            int id=p.at(b),was=p.down;p.down=-1;ReleaseCapture();
            if(was==id && id>=0){p.focus=id;p.action(id);}return 0;}
        case WM_KEYDOWN:
            if(a==VK_TAB){p.tabbing=true;do{p.focus=(p.focus+N+((GetKeyState(VK_SHIFT)&0x8000)?-1:1))%N;}while(p.locked(p.focus));InvalidateRect(w,nullptr,FALSE);}
            if((a==VK_RETURN||a==VK_SPACE)&&!(b&(1LL<<30)))p.action(p.focus);
            return 0;
        case WM_FINISHED:p.finish();InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_CLOSE:if(p.armed()){p.closing=true;p.control.stop=true;return 0;}DestroyWindow(w);return 0;
        case WM_DESTROY:PostQuitMessage(0);return 0;
        case WM_DPICHANGED:{
            p.scale=LOWORD(a);RECT r{0,0,p.px(VW),p.px(VH)};
            AdjustWindowRectExForDpi(&r,DWORD(GetWindowLongPtrW(w,GWL_STYLE)),FALSE,0,p.scale);
            RECT* pos=reinterpret_cast<RECT*>(b);
            SetWindowPos(w,nullptr,pos->left,pos->top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
            InvalidateRect(w,nullptr,FALSE);return 0;}
        }
        return DefWindowProcW(w,m,a,b);
    }
    int open(){
        auto instance=GetModuleHandleW(nullptr);
        WNDCLASSW wcx{};wcx.hInstance=instance;wcx.lpfnWndProc=proc;wcx.lpszClassName=L"TwinFrameControlPanel";
        wcx.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wcx.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
        winCheck(RegisterClassW(&wcx)!=0,L"Register control panel");
        scale=GetDpiForSystem();DWORD style=WS_CAPTION|WS_MINIMIZEBOX|WS_SYSMENU;
        RECT r{0,0,px(VW),px(VH)};
        AdjustWindowRectExForDpi(&r,style,FALSE,0,scale);
        RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
        int width=r.right-r.left,height=r.bottom-r.top;
        HWND w=CreateWindowExW(0,wcx.lpszClassName,L"TwinFrame V1.0  \u00b7  Suyash Jevaria",style,work.left+std::max(0,(int(work.right-work.left)-width)/2),
            work.top+std::max(0,(int(work.bottom-work.top)-height)/2),width,height,nullptr,nullptr,instance,this);
        winCheck(w!=nullptr,L"Create controller");BOOL dark=TRUE;DwmSetWindowAttribute(w,20,&dark,sizeof(dark));
        SetTimer(w,1,500,nullptr);ShowWindow(w,SW_SHOWNORMAL);UpdateWindow(w);
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        return 0;
    }
};
