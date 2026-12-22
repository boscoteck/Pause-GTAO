#pragma once
#include <tlhelp32.h>
#include <winternl.h>
extern "C" NTSTATUS NTAPI NtSuspendProcess(HANDLE);
extern "C" NTSTATUS NTAPI NtResumeProcess(HANDLE);

// -1 si l'état est inconnu, 0 si actif, 1 si tous les threads sont suspendus.
// La mémoire de la liste des threads est libérée dès la fin de la lecture.
int threadState(DWORD pid,bool own){
    ULONG need=0;
    NtQuerySystemInformation(SystemProcessInformation,nullptr,0,&need);
    if(!need||need>64*1024*1024)return -1;
    const ULONG size=need+65536;
    auto release=[](BYTE* ptr){VirtualFree(ptr,0,MEM_RELEASE);};
    std::unique_ptr<BYTE,decltype(release)> memory(static_cast<BYTE*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE)),release);
    if(!memory||NtQuerySystemInformation(SystemProcessInformation,memory.get(),size,&need)<0||need>size)return -1;
    for(ULONG off=0;need-off>=sizeof(SYSTEM_PROCESS_INFORMATION);){
        auto p=reinterpret_cast<const SYSTEM_PROCESS_INFORMATION*>(memory.get()+off);
        ULONG bytes=p->NextEntryOffset?p->NextEntryOffset:need-off;
        if(bytes>need-off||bytes<sizeof(*p))break;
        if(ULONG_PTR(p->UniqueProcessId)==pid){
            DWORD n=p->NumberOfThreads;
            if(!n||n>(bytes-sizeof(*p))/sizeof(SYSTEM_THREAD_INFORMATION))return -1;
            auto threads=reinterpret_cast<const SYSTEM_THREAD_INFORMATION*>(p+1);
            DWORD count=0;
            for(DWORD i=0;i<n;++i){
                auto &t=threads[i];
                if(t.ThreadState==5&&(t.WaitReason==5||t.WaitReason==12))++count;
            }
            if(count==n)return 1;
            return count&&own?-1:0;
        }
        if(!p->NextEntryOffset)break;
        off+=bytes;
    }
    return -1;
}
struct Game {
    Handle watch,held;
    DWORD pid=0,session=0;
    wstring path,error;
    bool paused=false;
    ULONGLONG since=0;
    Game(){ProcessIdToSessionId(GetCurrentProcessId(),&session);}
    ~Game(){if(held&&alive())NtResumeProcess(held.get());}
    bool alive()const{return watch&&WaitForSingleObject(watch.get(),0)==WAIT_TIMEOUT;}
    void clear(){
        if(held&&alive())return;
        held.reset();watch.reset();pid=0;path.clear();error.clear();paused=false;
    }
    static wstring image(HANDLE h){
        wchar_t buf[MAX_PATH]{};DWORD len=MAX_PATH;
        return QueryFullProcessImageNameW(h,0,buf,&len)?wstring(buf,len):wstring();
    }
    void discover(const wstring &filter){
        if(alive())return;
        clear();
        Handle list(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
        PROCESSENTRY32W e{};e.dwSize=sizeof e;
        if(list.get()==INVALID_HANDLE_VALUE||!Process32FirstW(list.get(),&e)){
            error=tr(L"Lecture de la liste des processus impossible.",L"Cannot read the process list.");return;
        }
        do {
            if(!supported(e.szExeFile))continue;
            DWORD id=e.th32ProcessID,sid{};
            if(!ProcessIdToSessionId(id,&sid)||sid!=session)continue;
            Handle h(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,id));
            if(!h){error=tr(L"Windows refuse l’accès au jeu.",L"Windows denied access to the game.");continue;}
            wstring file=image(h.get());
            if(!gamePath(file)||!equal(leaf(file),e.szExeFile)){error=tr(L"Chemin du jeu non vérifié.",L"Could not verify the game path.");continue;}
            if(!filter.empty()&&!equal(filter,file)){error=tr(L"Autre installation active. Vérifiez le choix dans Options.",L"Another installation is running. Check Options.");continue;}
            if(watch){clear();error=tr(L"Plusieurs jeux ouverts. Choisissez un fichier dans Options.",L"Multiple games are running. Select a file in Options.");return;}
            watch=std::move(h);pid=id;path=file;
        }while(Process32NextW(list.get(),&e));
        if(watch)error.clear();
    }
    void update(){
        if(!alive()){clear();return;}
        if(held&&GetTickCount64()-since<1000)return;
        int s=threadState(pid,bool(held));
        if(s>=0){paused=s==1;if(!paused)held.reset();}
    }
    bool change(bool stop,const wstring &filter){
        if(!alive())return false;
        update();
        if(!alive()||paused==stop)return false;
        if(stop){
            Game check;
            check.discover(filter);
            if(!check.alive()||check.pid!=pid||!alive())return false;
        }
        Handle temp;
        if(!held){
            // Le droit de suspension n’est demandé que pour une action explicite.
            temp.reset(OpenProcess(PROCESS_SUSPEND_RESUME|PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid));
            if(!temp||!equal(image(temp.get()),path)||!alive()||WaitForSingleObject(temp.get(),0)!=WAIT_TIMEOUT)return false;
        }
        HANDLE target=held?held.get():temp.get();
        if((stop?NtSuspendProcess(target):NtResumeProcess(target))!=0)return false;
        if(stop){held=std::move(temp);since=GetTickCount64();}
        else held.reset();
        paused=stop;
        return true;
    }
};
