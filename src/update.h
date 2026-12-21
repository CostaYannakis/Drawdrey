#pragma once
#include "files.h"
#include <bcrypt.h>
#include <memory>

#ifndef DRAWDREY_BUILD
#define DRAWDREY_BUILD 0
#endif

namespace updates {
using namespace paint;
#include "publisher.h"
constexpr U installed=DRAWDREY_BUILD;
constexpr DWORD limit=32*1024*1024;
using Bytes=vector<BYTE>;
using Digest=std::array<BYTE,32>;

struct Release {
    U build=0;
    Digest hash{};
};
inline Digest digest(const BYTE* data,size_t size) {
    Digest result{};
    files::check(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,const_cast<BYTE*>(data),
                            ULONG(size),result.data(),ULONG(result.size()))>=0);
    return result;
}
// A fixed-width manifest binds a release number to one exact Windows executable.
// Verification uses the publisher key embedded at build time.
inline Release verify(const Bytes& bytes) {
    files::check(bytes.size()==104 && memcmp(bytes.data(),"DDUP",4)==0);
    auto hash=digest(bytes.data(),40);
    BCRYPT_KEY_HANDLE key=nullptr;
    files::check(BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE,nullptr,BCRYPT_ECCPUBLIC_BLOB,
        &key,const_cast<BYTE*>(publisherKey),sizeof(publisherKey),0)>=0);
    auto status=BCryptVerifySignature(key,nullptr,hash.data(),ULONG(hash.size()),
                                      const_cast<BYTE*>(bytes.data()+40),64,0);
    BCryptDestroyKey(key);
    files::check(status>=0);
    Release info;
    memcpy(&info.build,bytes.data()+4,4);
    memcpy(info.hash.data(),bytes.data()+8,info.hash.size());
    files::check(info.build>0);
    return info;
}
inline void verifyExe(const Bytes& data,const Release& r) {
    files::check(data.size()>2 && data.size()<=limit && data[0]=='M' && data[1]=='Z' &&
                 digest(data.data(),data.size())==r.hash);
}
inline Bytes read(const wstring& file,DWORD maxSize) {
    files::File f;
    f.h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    LARGE_INTEGER length{};
    files::check(f.h!=INVALID_HANDLE_VALUE && GetFileSizeEx(f.h,&length) && length.QuadPart>0 && length.QuadPart<=maxSize);
    Bytes data(static_cast<size_t>(length.QuadPart));f.read(data.data(),DWORD(data.size()));
    return data;
}
inline wstring folder(REFKNOWNFOLDERID id) {
    PWSTR path=nullptr;
    if(FAILED(SHGetKnownFolderPath(id,0,nullptr,&path)))return {};
    wstring result=path;CoTaskMemFree(path);return result;
}
// Only use explicit installation locations. Never look for gh.exe beside the artwork.
inline wstring githubCli() {
    auto local=folder(FOLDERID_LocalAppData);
    for(const auto& file:{folder(FOLDERID_ProgramFiles)+L"\\GitHub CLI\\gh.exe",
            local+L"\\Programs\\GitHub CLI\\gh.exe",local+L"\\Microsoft\\WinGet\\Links\\gh.exe",
            folder(FOLDERID_Profile)+L"\\scoop\\apps\\gh\\current\\bin\\gh.exe"}) {
        if(files::exists(file))return file;
    }
    wstring base=folder(FOLDERID_Profile)+L"\\.local\\tools\\";
    WIN32_FIND_DATAW data{};
    HANDLE find=FindFirstFileW((base+L"github-cli-*").c_str(),&data);
    wstring best;
    if(find!=INVALID_HANDLE_VALUE){
        do {
            wstring path=base+data.cFileName+L"\\bin\\gh.exe";
            if(path>best && files::exists(path))best=path;
        } while(FindNextFileW(find,&data));
        FindClose(find);
    }
    return best;
}

struct Scratch {
    wstring dir,path;
    Scratch() {
        GUID guid{};files::hr(CoCreateGuid(&guid));
        wchar_t name[50]={};StringFromGUID2(guid,name,50);
        auto local=folder(FOLDERID_LocalAppData);
        files::check(!local.empty());
        dir=local+L"\\Drawdrey-"+name;
        path=dir+L"\\asset";
        files::check(CreateDirectoryW(dir.c_str(),nullptr)!=FALSE);
    }
    ~Scratch(){DeleteFileW(path.c_str());RemoveDirectoryW(dir.c_str());}
};
enum class Result { Waiting, Available, Current, NoCli, Network, Invalid, Ready };
struct Failure {Result code;};
// Use the user's existing GitHub CLI login. No access token passes through Drawdrey.
inline Bytes fetch(U build,const std::atomic<bool>& stop) {
    auto cli=githubCli();
    if(cli.empty())throw Failure{Result::NoCli};
    Scratch temp;
    wstring cmd=L"\""+cli+L"\" release download ";
    if(build)cmd+=L"build-"+std::to_wstring(build)+L" ";
    cmd+=L"--repo github.com/CostaYannakis/Drawdrey --pattern ";
    cmd+=build?L"Drawdrey.exe":L"Drawdrey.update";
    cmd+=L" --output asset";
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION child{};
    if(!CreateProcessW(cli.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                       nullptr,temp.dir.c_str(),&si,&child))throw Failure{Result::NoCli};
    CloseHandle(child.hThread);
    auto deadline=GetTickCount64()+(build?90000:25000);
    DWORD result=WAIT_TIMEOUT;
    while(!stop && GetTickCount64()<deadline && (result=WaitForSingleObject(child.hProcess,100))==WAIT_TIMEOUT) {}
    DWORD code=1;
    if(result==WAIT_OBJECT_0)GetExitCodeProcess(child.hProcess,&code);
    else {TerminateProcess(child.hProcess,1);WaitForSingleObject(child.hProcess,1000);}
    CloseHandle(child.hProcess);
    if(code || stop)throw Failure{Result::Network};
    return read(temp.path,build?limit:104);
}
struct Client {
    std::atomic<bool> done{false}, stop{false};
    std::thread worker;
    Result result=Result::Waiting;
    Release release;
    Bytes data;
    bool manual=false,available=false,downloading=false;
    ULONGLONG due=0;
    ~Client(){stop=true;if(worker.joinable())worker.join();}
    bool busy() const {return worker.joinable();}
    void start(bool user,bool download=false) {
        if(busy()){manual|=user;return;}
        done=false;manual=user;downloading=download;
        due=GetTickCount64()+30*60*1000;
        worker=std::thread([this,download] {
            try {
                if(download) {
                    files::check(release.build>installed);
                    auto payload=fetch(release.build,stop);
                    verifyExe(payload,release);
                    data=std::move(payload);
                    result=Result::Ready;
                } else {
                    release=verify(fetch(0,stop));
                    result=release.build>installed?Result::Available:Result::Current;
                }
            } catch(const Failure& f){result=f.code;}
            catch(...){result=Result::Invalid;}
            done=true;
        });
    }
    Result poll() {
        if(!busy() || !done)return Result::Waiting;
        worker.join();downloading=false;
        if(result==Result::Available) available=true;
        if(result==Result::Current) available=false;
        return result;
    }
};

inline wstring executable() {
    wchar_t path[32768]={};DWORD n=GetModuleFileNameW(nullptr,path,_countof(path));
    files::check(n && n<_countof(path));return path;
}
// Stage next to the old executable, verify the on-disk bytes, then swap names.
// Retain the old build for rollback. Never replace a drawing or a pre-existing backup.
inline wstring install(const wstring& exe,const Release& release,const Bytes& bytes) {
    files::check(release.build>installed);
    verifyExe(bytes,release);
    wstring suffix=L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
    wstring staged=exe+suffix+L".tmp",backup=exe+suffix+L".bak";
    files::File file;
    file.h=CreateFileW(staged.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    files::check(file.h!=INVALID_HANDLE_VALUE);
    try {
        file.write(bytes.data(),DWORD(bytes.size()));files::check(FlushFileBuffers(file.h)!=FALSE);file.close();
        verifyExe(read(staged,limit),release);
        files::check(MoveFileW(exe.c_str(),backup.c_str())!=FALSE);
        if(!MoveFileW(staged.c_str(),exe.c_str())) {
            MoveFileW(backup.c_str(),exe.c_str());
            throw std::runtime_error("Could not install update");
        }
    } catch(...) {file.close();DeleteFileW(staged.c_str());throw;}
    return backup;
}
inline bool launch(const wstring& exe,const wstring& file) {
    wstring cmd=L"\""+exe+L"\"";
    if(!file.empty())cmd+=L" \""+file+L"\"";
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION child{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&child))return false;
    CloseHandle(child.hThread);CloseHandle(child.hProcess);return true;
}
} // namespace updates
