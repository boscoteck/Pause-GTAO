#pragma once
#include <shlobj.h>
#include <string>
#include <vector>
#include <charconv>
#include <memory>
#include <algorithm>
using std::wstring;
using std::string;
using std::to_wstring;
struct Closer { void operator()(HANDLE h)const {if(h && h!=INVALID_HANDLE_VALUE) CloseHandle(h);} };
using Handle=std::unique_ptr<void,Closer>;
constexpr wchar_t title[]=L"Pause GTAO";
constexpr wchar_t enhanced[]=L"GTA5_Enhanced.exe",legacy[]=L"GTA5.exe";
bool equal(const wstring& a,const wstring& b){
    return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
}
bool supported(const wstring& name){return equal(name,enhanced)||equal(name,legacy);}
bool supported(const wchar_t* name){
    return CompareStringOrdinal(name,-1,enhanced,-1,TRUE)==CSTR_EQUAL ||
           CompareStringOrdinal(name,-1,legacy,-1,TRUE)==CSTR_EQUAL;
}
wstring leaf(const wstring& s){return s.substr(s.find_last_of(L'\\')+1);}
wstring parent(const wstring& s){return s.substr(0,(std::max)(size_t(3),s.find_last_of(L'\\')));}
bool local(const wstring& s){
    if(s.size()<3||s.size()>=MAX_PATH||s[1]!=L':'||s[2]!=L'\\'||!iswascii(s[0])||!iswalpha(s[0])) return false;
    if(s.find_first_of(L"/:*?\"<>|",2)!=wstring::npos) return false;
    for(wchar_t c:s) if(c<32) return false;
    wchar_t path[MAX_PATH]{};
    DWORD n=GetFullPathNameW(s.c_str(),MAX_PATH,path,nullptr);
    if(!n || n>=MAX_PATH || !equal(path,s)) return false;
    auto type=GetDriveTypeW(s.substr(0,3).c_str());
    return type==DRIVE_FIXED || type==DRIVE_REMOVABLE;
}
bool gamePath(const wstring& s){return local(s)&&supported(leaf(s));}
bool regular(const wstring& s){
    DWORD a=GetFileAttributesW(s.c_str());
    return a!=INVALID_FILE_ATTRIBUTES && !(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
wstring locate(){
    auto check=[](wstring dir)->wstring{
        if(!dir.empty() && dir.back()!=L'\\') dir+=L"\\";
        for(auto name:{enhanced,legacy}){
            wstring path=dir+name;
            if(gamePath(path)&&regular(path)) return path;
        }
        return {};
    };
    for(auto hive:{HKEY_LOCAL_MACHINE,HKEY_CURRENT_USER}) for(auto view:{KEY_WOW64_32KEY,KEY_WOW64_64KEY}){
        HKEY root{};
        if(RegOpenKeyExW(hive,L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",0,KEY_READ|view,&root))continue;
        wstring found;
        for(DWORD i=0;i<4096;i++){
            wchar_t name[256]{},val[512]{};
            DWORD count=256,length=sizeof val;
            if(RegEnumKeyExW(root,i,name,&count,nullptr,nullptr,nullptr,nullptr)) break;
            if(RegGetValueW(root,name,L"DisplayName",RRF_RT_REG_SZ,nullptr,val,&length)||!wcsstr(val,L"Grand Theft Auto V"))continue;
            length=sizeof val;
            if(!RegGetValueW(root,name,L"InstallLocation",RRF_RT_REG_SZ,nullptr,val,&length)){
                found=check(val);
                if(!found.empty())break;
            }
        }
        RegCloseKey(root);
        if(!found.empty()) return found;
    }
    for(wchar_t letter=L'C';letter<=L'Z';++letter){
        wstring disk=L"C:\\";disk[0]=letter;
        if(GetDriveTypeW(disk.c_str())!=DRIVE_FIXED)continue;
        for(auto base:{L"",L"GTA5\\",L"Jeux\\",L"Games\\",L"Rockstar Games\\",L"Epic Games\\",
            L"SteamLibrary\\steamapps\\common\\",L"Program Files (x86)\\Steam\\steamapps\\common\\",
            L"Program Files\\Rockstar Games\\",L"Program Files\\Epic Games\\",L"XboxGames\\"}){
            if(GetFileAttributesW((disk+base).c_str())==INVALID_FILE_ATTRIBUTES)continue;
            for(auto sub:{L"GTAVEnhanced",L"Grand Theft Auto V Enhanced",L"GTA V Enhanced",L"GTAV_Enhanced",
                         L"GTAV",L"GTA5",L"Grand Theft Auto V",L"Grand Theft Auto V Enhanced\\Content",
                         L"GTAVLegacy",L"GTA V Legacy",L"Grand Theft Auto V Legacy",L"GTA V",L"GTAV_Legacy"}){
                auto path=check(disk+base+sub);
                if(!path.empty())return path;
            }
        }
    }
    return {};
}
constexpr UINT shift=65536,ctrl=131072,alt=262144;
bool allowed(UINT key){
    if(!key)return true;
    if(key&~(255u|shift|ctrl|alt))return false;
    UINT v=key&255;
    return (v>='A'&&v<='Z')||(v>='0'&&v<='9')||(v>=VK_NUMPAD0&&v<=VK_DIVIDE)
        ||(v>=0xBA&&v<=0xC0)||(v>=0xDB&&v<=0xDF)||v==0xE2
        ||(v>=VK_F1&&v<=VK_F24&&v!=VK_F12)
        ||((key&(ctrl|alt))&&(v==VK_SPACE||v==VK_PAUSE||v==VK_INSERT||(v>=VK_PRIOR&&v<=VK_DOWN)));
}
struct Settings {
    UINT keys[2]={ctrl|shift|VK_F9,ctrl|shift|VK_F10};
    bool minimize=true,close=false,bad=false,english=false;
    wstring path,root;
    bool parse(string raw){
        if(raw.size()>4096||raw.find('\0')!=string::npos)return false;
        if(raw.compare(0,3,"\xEF\xBB\xBF")==0)raw.erase(0,3);
        std::vector<string> lines;
        for(size_t start=0;start<raw.size();){
            size_t end=raw.find('\n',start);
            auto text=raw.substr(start,end-start);
            if(!text.empty()&&text.back()=='\r')text.pop_back();
            lines.push_back(text);
            if(end==string::npos)break;
            start=end+1;
        }
        if(lines.size()!=3&&lines.size()!=5&&lines.size()!=6)return false;
        if(lines.size()==6&&lines[5]!="en"&&lines[5]!="fr")return false;
        UINT parsed[2]{};
        for(int i=0;i<2;i++){
            auto &s=lines[i];
            auto v=std::from_chars(s.data(),s.data()+s.size(),parsed[i]);
            if(v.ec!=std::errc{}||v.ptr!=s.data()+s.size()||!allowed(parsed[i]))return false;
        }
        if(parsed[0]&&parsed[0]==parsed[1])return false;
        if(lines.size()>=5)for(int i:{3,4})if(lines[i]!="1"&&lines[i]!="0")return false;
        wchar_t file[MAX_PATH]{};
        if(!lines[2].empty()&&(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,lines[2].c_str(),-1,file,MAX_PATH)||!gamePath(file)))return false;
        path=file;
        keys[0]=parsed[0];keys[1]=parsed[1];
        minimize=lines.size()==3||lines[3]=="1";
        close=lines.size()>=5&&lines[4]=="1";
        english=lines.size()==6&&lines[5]=="en";
        return true;
    }
    void load(){
        PWSTR app=nullptr;
        if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&app))) {bad=true;return;}
        wstring base=app;CoTaskMemFree(app);
        root=base+L"\\Pause GTAO";
        wstring file=root+L"\\options-v31.txt";
        if(GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES)file=root+L"\\options.txt";
        if(GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES)file=base+L"\\GtaPause\\options.txt";
        if(!regular(file))return;
        bad=true;
        Handle h(CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        LARGE_INTEGER size{};
        if(h.get()==INVALID_HANDLE_VALUE || !GetFileSizeEx(h.get(),&size)||size.QuadPart>4096||size.QuadPart<=0)return;
        string raw(size_t(size.QuadPart),0);DWORD n{};
        if(ReadFile(h.get(),raw.data(),DWORD(raw.size()),&n,nullptr)&&n==raw.size())bad=!parse(raw);
    }
    bool save(){
        if(root.empty()||!local(root))return false;
        CreateDirectoryW(root.c_str(),nullptr);
        if(GetFileAttributesW(root.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)return false;
        char utf[1024]{};
        if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path.c_str(),-1,utf,sizeof utf,nullptr,nullptr))return false;
        string text=std::to_string(keys[0])+"\r\n"+std::to_string(keys[1])+"\r\n"+utf+"\r\n"+(minimize?"1":"0")+"\r\n"+(close?"1":"0")+"\r\n";
        text+=english?"en\r\n":"fr\r\n";
        wstring tmp=root+L"\\prefs-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64())+L".tmp";
        Handle h(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(h.get()==INVALID_HANDLE_VALUE)return false;
        DWORD n{};
        bool ok=WriteFile(h.get(),text.data(),DWORD(text.size()),&n,nullptr)&&n==text.size();
        h.reset();
        if(ok && MoveFileExW(tmp.c_str(),(root+L"\\options-v31.txt").c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){bad=false;return true;}
        DeleteFileW(tmp.c_str());return false;
    }
};
