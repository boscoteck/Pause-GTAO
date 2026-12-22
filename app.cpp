#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include "settings.h"
namespace {
Settings cfg;
const wchar_t* tr(const wchar_t* fr,const wchar_t* en){return cfg.english?en:fr;}
}
#include "game.h"

namespace {
struct ShellApartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    ~ShellApartment(){if(SUCCEEDED(result))CoUninitialize();}
};
HINSTANCE instance;
HWND mainWin;
HFONT smallFont;
Game game;
wstring detected,notice,lastState,lastDetail;
ULONGLONG until=0;
bool bound[2]{},inTray=false,changing=false,expanded=false,ready=false;
UINT taskbar;
int editing=0;
UINT pending=0;
constexpr UINT trayEvent=WM_APP+14;
constexpr int hotBase=1570;
int initialHeight=0;

void updateLabels(){
    SetDlgItemTextW(mainWin,102,tr(L"Suspendre",L"Suspend"));
    SetDlgItemTextW(mainWin,103,tr(L"Reprendre",L"Resume"));
    for(int id:{102,103})InvalidateRect(GetDlgItem(mainWin,id),nullptr,TRUE);
}
wstring label(UINT k){
    if(!k)return {};
    UINT v=k&255;
    wstring s;
    if(k&ctrl)s+=L"Ctrl + ";
    if(k&alt)s+=L"Alt + ";
    if(k&shift)s+=tr(L"Maj + ",L"Shift + ");
    if(v>=VK_F1&&v<=VK_F24)return s+L"F"+to_wstring(v-VK_F1+1);
    if(v>=VK_NUMPAD0&&v<=VK_DIVIDE)return s+tr(L"Pavé num. ",L"Num ")+L"0123456789*+,−./"[v-VK_NUMPAD0];
    if(v==VK_SPACE)return s+tr(L"Espace",L"Space");
    if(v==VK_PAUSE)return s+L"Pause";
    if(v==VK_INSERT)return s+tr(L"Inser",L"Insert");
    if(v>=VK_PRIOR&&v<=VK_DOWN){
        const wchar_t* names[]={tr(L"Page préc.",L"Page Up"),tr(L"Page suiv.",L"Page Down"),
            tr(L"Fin",L"End"),tr(L"Début",L"Home"),tr(L"Gauche",L"Left"),tr(L"Haut",L"Up"),
            tr(L"Droite",L"Right"),tr(L"Bas",L"Down")};
        return s+names[v-VK_PRIOR];
    }
    if(v>='A'&&v<='Z')return s+wchar_t(v);
    BYTE state[256]{};wchar_t text[64]{};
    UINT scan=MapVirtualKeyW(v,MAPVK_VK_TO_VSC);
    if(!ToUnicode(v,scan,state,text,63,4))GetKeyNameTextW(LONG(scan<<16),text,63);
    return s+text;
}
UINT mods(UINT key){
    return ((key&shift)?MOD_SHIFT:0)|((key&ctrl)?MOD_CONTROL:0)|((key&alt)?MOD_ALT:0);
}
void unbind(){
    for(int i=0;i<2;++i){
        if(bound[i])UnregisterHotKey(mainWin,hotBase+i);
        bound[i]=false;
    }
    ready=false;
}
void info(const wstring &s){notice=s;until=GetTickCount64()+6000;}
void save(){if(!cfg.save())info(tr(L"Enregistrement des préférences impossible.",L"Could not save your settings."));}
wstring file(){return game.alive()?game.path:cfg.path.empty()?detected:cfg.path;}
bool tray(DWORD cmd){
    NOTIFYICONDATAW n{};n.cbSize=sizeof n;n.hWnd=mainWin;n.uID=1;
    n.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;n.uCallbackMessage=trayEvent;
    n.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    wstring tip=wstring(title)+L" • "+lastState;
    if(!lastDetail.empty())tip+=tr(L" • Vérifier les options",L" • Check options");
    wcsncpy_s(n.szTip,tip.c_str(),_TRUNCATE);
    return Shell_NotifyIconW(cmd,&n)!=FALSE;
}
void hideWindow(){
    if(!inTray&&!tray(NIM_ADD)){info(tr(L"Icône de notification indisponible.",L"The notification area icon is unavailable."));return;}
    inTray=true;ShowWindow(mainWin,SW_HIDE);
}
void restore(){
    if(inTray){tray(NIM_DELETE);inTray=false;}
    ShowWindow(mainWin,SW_RESTORE);SetForegroundWindow(mainWin);
}
void refresh(bool scan=false){
    if(changing)return;
    if(scan&&!cfg.bad){
        if(!game.alive())game.discover(cfg.path);
        if(game.alive())game.update();
    }
    bool live=game.alive();
    if(live)detected=game.path;
    if(live!=ready){
        unbind();
        if(live)for(int i=0;i<2;++i){
            UINT k=cfg.keys[i];
            bound[i]=k&&RegisterHotKey(mainWin,hotBase+i,MOD_NOREPEAT|mods(k),k&255);
        }
        ready=live;
    }
    for(int i=0;i<2;++i){
        auto b=GetDlgItem(mainWin,102+i);
        bool enabled=live&&game.paused==(i==1);
        if(bool(IsWindowEnabled(b))!=enabled)EnableWindow(b,enabled);
    }
    wstring current=file();
    wstring state=current.empty()?L"GTA V":equal(leaf(current),legacy)?L"GTA V Legacy":L"GTA V Enhanced";
    state+=L"  ·  ";
    state+=live?(game.paused?tr(L"Suspendu",L"Suspended"):tr(L"En cours",L"Running")):game.error.empty()?tr(L"Jeu fermé",L"Not running"):tr(L"Indisponible",L"Unavailable");
    wstring detail=game.error;
    if(!live&&!cfg.path.empty()&&!regular(cfg.path))detail=tr(L"Fichier absent. Vérifiez le chemin dans Options.",L"File not found. Check the path in Options.");
    if(live)for(int i=0;i<2;i++)if(cfg.keys[i]&&!bound[i])detail=tr(L"Raccourci indisponible pour ",L"Shortcut unavailable for ")+wstring(i?tr(L"Reprendre",L"Resume"):tr(L"Suspendre",L"Suspend"))+tr(L". Vérifiez les options.",L". Check Options.");
    if(cfg.bad)detail=tr(L"Réglages invalides. Vérifiez les options avant utilisation.",L"Invalid settings. Check Options before using the app.");
    if(GetTickCount64()<until)detail=notice;
    bool changed=state!=lastState||detail!=lastDetail;
    if(state!=lastState)SetDlgItemTextW(mainWin,101,state.c_str());
    if(detail!=lastDetail)SetDlgItemTextW(mainWin,105,detail.c_str());
    lastState=state;lastDetail=detail;
    if(!IsIconic(mainWin)&&expanded!=!detail.empty()){
        expanded=!detail.empty();
        RECT rc{},extra{0,0,0,28};MapDialogRect(mainWin,&extra);
        GetWindowRect(mainWin,&rc);
        SetWindowPos(mainWin,nullptr,0,0,rc.right-rc.left,initialHeight+(expanded?extra.bottom:0),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    if(inTray&&changed)tray(NIM_MODIFY);
}
void act(bool stop){
    if(changing||!game.alive()||game.paused==stop)return;
    if(!game.change(stop,cfg.path))info(tr(L"Commande refusée ou état du jeu modifié.",L"Action denied or game status changed."));
    else notice.clear();
    refresh();
}
INT_PTR CALLBACK capture(HWND w,UINT msg,WPARAM wp,LPARAM){
    if(msg==WM_INITDIALOG){
        if(cfg.english){
            SetDlgItemTextW(w,201,L"Press a key or a key combination.");
            SetDlgItemTextW(w,202,L"A single key such as $ or * is enough. Press Esc to cancel.");
            SetDlgItemTextW(w,203,L"Clear shortcut");
            SetDlgItemTextW(w,IDCANCEL,L"Cancel");
        }
        SetWindowTextW(w,editing?tr(L"Raccourci • Reprendre",L"Shortcut • Resume"):tr(L"Raccourci • Suspendre",L"Shortcut • Suspend"));
        return TRUE;
    }
    if(msg==WM_COMMAND){
        if(LOWORD(wp)==IDCANCEL){DestroyWindow(w);return TRUE;}
        if(LOWORD(wp)==203){pending=0;DestroyWindow(w);return TRUE;}
    }
    if(msg==WM_CLOSE){DestroyWindow(w);return TRUE;}
    return FALSE;
}
// Filtre local à la boucle du dialogue de saisie.
HWND keyDialog=nullptr;
void editKey(int index){
    editing=index;pending=UINT_MAX;
    keyDialog=CreateDialogW(instance,MAKEINTRESOURCEW(200),mainWin,capture);
    if(!keyDialog)return;
    EnableWindow(mainWin,FALSE);ShowWindow(keyDialog,SW_SHOW);
    MSG m{};bool accepted=false;
    while(IsWindow(keyDialog)){
        int result=GetMessageW(&m,nullptr,0,0);
        if(result<=0){if(result==0)PostQuitMessage(int(m.wParam));break;}
        if((m.message==WM_KEYDOWN||m.message==WM_SYSKEYDOWN)&&(m.hwnd==keyDialog||IsChild(keyDialog,m.hwnd))){
            UINT v=UINT(m.wParam);
            if(v==VK_ESCAPE)break;
            if(v==VK_SHIFT||v==VK_CONTROL||v==VK_MENU)continue;
            if(v!=VK_TAB&&v!=VK_RETURN){
                UINT k=v|((GetKeyState(VK_CONTROL)<0)?ctrl:0)|((GetKeyState(VK_SHIFT)<0)?shift:0)|((GetKeyState(VK_MENU)<0)?alt:0);
                if(!allowed(k)||k==cfg.keys[1-index]){
                    SetDlgItemTextW(keyDialog,202,k==cfg.keys[1-index]?tr(L"Cette touche est déjà attribuée.",L"This key is already assigned."):tr(L"Touche indisponible. Essayez une autre touche.",L"Key unavailable. Try another key."));
                    continue;
                }
                pending=k;accepted=true;break;
            }
        }
        if(!IsDialogMessageW(keyDialog,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    }
    EnableWindow(mainWin,TRUE);
    if(IsWindow(keyDialog))DestroyWindow(keyDialog);
    keyDialog=nullptr;
    SetActiveWindow(mainWin);
    if(accepted||pending==0){cfg.keys[index]=pending;save();InvalidateRect(GetDlgItem(mainWin,102+index),nullptr,TRUE);}
}
void browse(){
    ShellApartment apartment;
    wchar_t path[MAX_PATH]{};
    OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=mainWin;
    o.lpstrFilter=tr(L"GTA V (Legacy et Enhanced)\0GTA5.exe;GTA5_Enhanced.exe\0",L"GTA V (Legacy and Enhanced)\0GTA5.exe;GTA5_Enhanced.exe\0");
    o.lpstrTitle=tr(L"Choisir le jeu",L"Choose game executable");o.lpstrFile=path;o.nMaxFile=MAX_PATH;
    o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    wstring start=parent(file());if(!start.empty())o.lpstrInitialDir=start.c_str();
    if(GetOpenFileNameW(&o)){
        if(!gamePath(path)||!regular(path))info(tr(L"Choisissez GTA5.exe ou GTA5_Enhanced.exe sur un disque local.",L"Choose GTA5.exe or GTA5_Enhanced.exe on a local drive."));
        else{game.clear();cfg.path=path;save();}
    }
}
wstring escape(const wstring& s){
    wstring out;
    for(auto c:s){out+=c;if(c==L'&')out+=c;}
    return out;
}
void applySettings(Settings next,bool reset){
    next.root=cfg.root;
    if(!next.save()){
        info(tr(L"Enregistrement impossible. Aucun réglage modifié.",L"Could not save. No settings have changed."));
        refresh();return;
    }
    if(reset){
        unbind();
        // Une pause en cours doit rester réversible après réinitialisation.
        if(!game.held)game.clear();
    }
    cfg=std::move(next);
    notice.clear();until=0;
    updateLabels();
    refresh(true);
    if(reset&&!game.alive()){detected=locate();refresh();}
}
void setLanguage(bool english){
    if(cfg.english==english)return;
    Settings next=cfg;
    next.english=english;
    applySettings(std::move(next),false);
}
INT_PTR CALLBACK confirmDefaults(HWND w,UINT msg,WPARAM wp,LPARAM){
    if(msg==WM_INITDIALOG){
        SetWindowTextW(w,tr(L"Rétablir les paramètres par défaut ?",L"Restore default settings?"));
        SetDlgItemTextW(w,301,tr(
            L"Remplacer tes réglages actuels ?\r\n\r\nFrançais et détection automatique du jeu\r\nCtrl + Maj + F9 et Ctrl + Maj + F10\r\nRéduire vers les icônes cachées et quitter avec la croix",
            L"Replace your current settings?\r\n\r\nFrench and automatic game detection\r\nCtrl + Shift + F9 and Ctrl + Shift + F10\r\nMinimize to the notification area and exit on close"));
        SetDlgItemTextW(w,IDOK,tr(L"Rétablir",L"Restore"));
        SetDlgItemTextW(w,IDCANCEL,tr(L"Annuler",L"Cancel"));
        SetFocus(GetDlgItem(w,IDCANCEL));return FALSE;
    }
    if(msg==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL)){
        EndDialog(w,LOWORD(wp));return TRUE;
    }
    if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
    return FALSE;
}
void resetOptions(){
    if(changing)return;
    if(inTray||IsIconic(mainWin))restore();
    changing=true;
    auto answer=DialogBoxW(instance,MAKEINTRESOURCEW(300),mainWin,confirmDefaults);
    changing=false;
    if(answer==IDOK)applySettings(Settings{},true);
    else refresh(true);
}
HMENU buildMenu(){
    HMENU root=CreatePopupMenu();
    if(!root)return nullptr;
    auto add=[](HMENU dest,UINT id,const wstring &text,bool checked=false,bool enabled=true){
        UINT flags=MF_STRING|(checked?MF_CHECKED:0)|(enabled?0:MF_GRAYED);
        AppendMenuW(dest,flags,id,text.c_str());
    };
    auto group=[&](const wchar_t* name){
        auto sub=CreatePopupMenu();
        AppendMenuW(root,MF_POPUP,reinterpret_cast<UINT_PTR>(sub),name);return sub;
    };
    auto line=[](HMENU m){AppendMenuW(m,MF_SEPARATOR,0,nullptr);};
    if(inTray||IsIconic(mainWin)){add(root,1,tr(L"Ouvrir Pause GTAO",L"Open Pause GTAO"));line(root);}
    auto keys=group(tr(L"Raccourcis clavier",L"Keyboard shortcuts"));
    for(int i=0;i<2;++i)add(keys,10+i,wstring(i?tr(L"Reprendre…\t",L"Resume…\t"):tr(L"Suspendre…\t",L"Suspend…\t"))+(cfg.keys[i]?escape(label(cfg.keys[i])):tr(L"Aucun",L"None")));
    auto files=group(tr(L"Exécutable du jeu",L"Game executable"));
    add(files,20,tr(L"Détection automatique",L"Auto-detect"),cfg.path.empty(),!game.held);
    add(files,21,tr(L"Parcourir…",L"Browse…"),!cfg.path.empty(),!game.held);
    line(files);
    auto path=file();
    add(files,22,path.empty()?tr(L"Aucun fichier détecté",L"No file detected"):escape(path),false,!path.empty());
    add(root,22,tr(L"Ouvrir le dossier du jeu",L"Open game folder"),false,!path.empty());
    line(root);
    auto mini=group(tr(L"Bouton Réduire (−)",L"Minimize button (−)"));
    add(mini,30,tr(L"Barre des tâches",L"Taskbar"),!cfg.minimize);add(mini,31,tr(L"Icônes cachées",L"Notification area"),cfg.minimize);
    auto close=group(tr(L"Bouton Fermer (×)",L"Close button (×)"));
    add(close,32,tr(L"Quitter l’application",L"Exit application"),!cfg.close);add(close,33,tr(L"Icônes cachées",L"Notification area"),cfg.close);
    line(root);
    auto language=group(tr(L"Langue",L"Language"));
    add(language,50,L"Français",!cfg.english);
    add(language,51,L"English",cfg.english);
    add(root,52,tr(L"Rétablir les paramètres par défaut…",L"Restore default settings…"));
    line(root);add(root,40,tr(L"Quitter",L"Exit"));
    return root;
}
void menu(POINT pt){
    if(changing)return;
    auto path=file();
    auto root=buildMenu();
    if(!root)return;
    SetForegroundWindow(mainWin);
    int id=TrackPopupMenu(root,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,pt.x,pt.y,0,mainWin,nullptr);
    DestroyMenu(root);
    PostMessageW(mainWin,WM_NULL,0,0);
    if(!id)return;
    if(id==50||id==51){setLanguage(id==51);return;}
    if(id==52){resetOptions();return;}
    if(id==1)restore();
    if(id==40){PostMessageW(mainWin,WM_APP+3,0,0);return;}
    if(id>=30&&id<=33){
        if(id<=31)cfg.minimize=id==31;else cfg.close=id==33;
        save();
    }
    if(id==22&&gamePath(path)){
        ShellApartment apartment;
        auto dir=parent(path);
        DWORD attrs=GetFileAttributesW(dir.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES||!(attrs&FILE_ATTRIBUTE_DIRECTORY)||
           INT_PTR(ShellExecuteW(mainWin,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
            info(tr(L"Impossible d’ouvrir le dossier du jeu.",L"Could not open the game folder."));
    }
    if(id==20&&!game.held){game.clear();cfg.path.clear();save();detected=locate();}
    if(id==10||id==11||(id==21&&!game.held)){
        if(inTray||IsIconic(mainWin))restore();
        changing=true;unbind();
        if(id==21)browse();else editKey(id-10);
        changing=false;
    }
    refresh(true);
}
}
#include "window.inl"
