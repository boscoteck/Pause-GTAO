namespace {
void draw(const DRAWITEMSTRUCT& d){
    bool enabled=!(d.itemState&ODS_DISABLED),options=d.CtlID==104;
    bool pressed=(d.itemState&ODS_SELECTED)!=0;
    RECT r=d.rcItem;
    FillRect(d.hDC,&r,GetSysColorBrush(enabled&&!options&&!pressed?COLOR_WINDOW:COLOR_BTNFACE));
    if(!options)FrameRect(d.hDC,&r,GetSysColorBrush(enabled?COLOR_3DSHADOW:COLOR_3DLIGHT));
    wchar_t text[64]{};
    GetWindowTextW(d.hwndItem,text,64);
    SetBkMode(d.hDC,TRANSPARENT);
    SetTextColor(d.hDC,GetSysColor(enabled?COLOR_BTNTEXT:COLOR_GRAYTEXT));
    auto previous=SelectObject(d.hDC,reinterpret_cast<HFONT>(SendMessageW(mainWin,WM_GETFONT,0,0)));
    wstring shortcut=options?L"":label(cfg.keys[d.CtlID-102]);
    int height=r.bottom-r.top;
    if(!shortcut.empty())r.bottom-=height/3;
    constexpr UINT format=DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS;
    DrawTextW(d.hDC,text,-1,&r,format);
    if(!shortcut.empty()){
        r=d.rcItem;r.top+=height/2;r.bottom-=height/12;
        SelectObject(d.hDC,smallFont);
        SetTextColor(d.hDC,GetSysColor(enabled?COLOR_3DDKSHADOW:COLOR_GRAYTEXT));
        DrawTextW(d.hDC,shortcut.c_str(),-1,&r,format);
    }
    SelectObject(d.hDC,previous);
    if((d.itemState&ODS_FOCUS)&&!(d.itemState&ODS_NOFOCUSRECT)){
        r=d.rcItem;InflateRect(&r,-3,-3);DrawFocusRect(d.hDC,&r);
    }
}
void closeApp(){
    if(changing)return;
    if(game.held&&game.alive()&&!game.change(false,cfg.path)&&game.held&&game.alive()){
        restore();info(tr(L"Reprise impossible. Vérifiez le jeu et réessayez.",L"Could not resume. Check the game and try again."));refresh();return;
    }
    DestroyWindow(mainWin);
}
INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(taskbar&&msg==taskbar&&inTray){
        if(!tray(NIM_ADD))restore();
        return TRUE;
    }
    switch(msg){
        case WM_INITDIALOG:{
            mainWin=w;
            auto icon=LoadIconW(instance,MAKEINTRESOURCEW(1));
            SendMessageW(w,WM_SETICON,ICON_BIG,LPARAM(icon));
            RECT r{};GetWindowRect(w,&r);initialHeight=r.bottom-r.top;
            LOGFONTW spec{};
            GetObjectW(reinterpret_cast<HFONT>(SendMessageW(w,WM_GETFONT,0,0)),sizeof spec,&spec);
            spec.lfHeight=MulDiv(spec.lfHeight,8,9);smallFont=CreateFontIndirectW(&spec);
            taskbar=RegisterWindowMessageW(L"TaskbarCreated");
            cfg.load();
            updateLabels();
            refresh(true);
            if(cfg.path.empty()&&!game.alive()){detected=locate();refresh();}
            SetTimer(w,1,3000,nullptr);
            return TRUE;
        }
        case WM_TIMER:
            if(wp==1)refresh(true);
            return TRUE;
        case WM_INPUTLANGCHANGE:InvalidateRect(GetDlgItem(w,102),nullptr,TRUE);InvalidateRect(GetDlgItem(w,103),nullptr,TRUE);break;
        case WM_DRAWITEM:
            if(wp>=102&&wp<=104&&lp){
                auto d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
                if(d->CtlID==wp&&d->hwndItem==GetDlgItem(w,int(wp)))draw(*d);
                return TRUE;
            }
            break;
        case WM_COMMAND:
            if(changing||HIWORD(wp)!=BN_CLICKED)return FALSE;
            if(LOWORD(wp)==102||LOWORD(wp)==103){act(LOWORD(wp)==102);return TRUE;}
            if(LOWORD(wp)==104){
                RECT r{};GetWindowRect(GetDlgItem(w,104),&r);menu({r.left,r.bottom});return TRUE;
            }
            break;
        case WM_HOTKEY:
            if(wp>=hotBase&&wp<hotBase+2&&!changing){
                int i=int(wp)-hotBase;UINT key=cfg.keys[i];
                if(bound[i]&&HIWORD(lp)==(key&255)&&(LOWORD(lp)&15u)==mods(key))act(i==0);
            }
            return TRUE;
        case WM_CONTEXTMENU:{
            POINT pt{short(LOWORD(lp)),short(HIWORD(lp))};
            if(lp==-1){pt={12,12};ClientToScreen(w,&pt);}
            menu(pt);return TRUE;
        }
        case WM_SYSCOMMAND:
            if((wp&0xfff0)==SC_MINIMIZE&&cfg.minimize){hideWindow();return TRUE;}
            break;
        case WM_SIZE:
            if(wp==SIZE_MINIMIZED&&cfg.minimize&&!inTray)hideWindow();
            break;
        case trayEvent:
            if(inTray){
                if(lp==WM_LBUTTONUP)restore();
                else if(lp==WM_RBUTTONUP){POINT pt{};GetCursorPos(&pt);menu(pt);}
            }
            return TRUE;
        case WM_CLOSE:
            if(!changing){if(cfg.close)hideWindow();else closeApp();}
            return TRUE;
        case WM_APP+3:closeApp();return TRUE;
        case WM_QUERYENDSESSION:SetWindowLongPtrW(w,DWLP_MSGRESULT,TRUE);return TRUE;
        case WM_ENDSESSION:if(wp&&game.held)game.change(false,cfg.path);break;
        case WM_DESTROY:
            KillTimer(w,1);unbind();if(inTray)tray(NIM_DELETE);
            if(smallFont)DeleteObject(smallFont);
            PostQuitMessage(0);return TRUE;
    }
    return FALSE;
}
}
int WINAPI wWinMain(_In_ HINSTANCE h,_In_opt_ HINSTANCE,_In_ PWSTR,_In_ int show){
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetProcessDPIAware();
    instance=h;
    Handle singleton(CreateMutexW(nullptr,FALSE,L"Local\\GtaPause_46cb3230"));
    if(!singleton||GetLastError()==ERROR_ALREADY_EXISTS){
        cfg.load();
        MessageBoxW(nullptr,tr(L"Quittez la version déjà ouverte avant de relancer Pause GTAO.",L"Exit the running version before starting Pause GTAO again."),title,MB_OK|MB_ICONINFORMATION);return 1;
    }
    auto w=CreateDialogW(h,MAKEINTRESOURCEW(100),nullptr,dialog);
    if(!w)return 1;
    ShowWindow(w,show==SW_HIDE?SW_SHOWNORMAL:show);
    MSG m{};
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    }
    return 0;
}
