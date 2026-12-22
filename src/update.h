#pragma once
#include "files.h"
#include <bcrypt.h>
#include <winhttp.h>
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
enum class Result { Waiting, Available, Current, Network, Invalid, Ready };
struct Failure {Result code;};
struct HttpCloser {
    void operator()(HINTERNET handle) const noexcept { WinHttpCloseHandle(handle); }
};
using HttpHandle=std::unique_ptr<void,HttpCloser>;
inline void requireHttp(bool ok) {
    if(!ok)throw Failure{Result::Network};
}
// GitHub redirects release assets to HTTPS download hosts. Only the signed
// build number controls the executable URL. No login, cookies or local files.
inline Bytes fetch(U build,const std::atomic<bool>& stop) {
    requireHttp(!stop);
    wstring path=L"/CostaYannakis/Drawdrey/releases/";
    if(build)path+=L"download/build-"+std::to_wstring(build)+L"/Drawdrey.exe";
    else path+=L"latest/download/Drawdrey.update";
    HttpHandle session(WinHttpOpen(L"Drawdrey/1.5.0",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                   WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
    requireHttp(session && WinHttpSetTimeouts(session.get(),4000,5000,5000,8000));
    HttpHandle connection(WinHttpConnect(session.get(),L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0));
    requireHttp(connection && !stop);
    HttpHandle request(WinHttpOpenRequest(connection.get(),L"GET",path.c_str(),nullptr,
                                         WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,
                                         WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH));
    DWORD disable=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    requireHttp(request && WinHttpSetOption(request.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable))
                        && WinHttpSetOption(request.get(),WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof(redirects)));
    requireHttp(!stop && WinHttpSendRequest(request.get(),WINHTTP_NO_ADDITIONAL_HEADERS,0,
                                          WINHTTP_NO_REQUEST_DATA,0,0,0)
                      && WinHttpReceiveResponse(request.get(),nullptr));
    DWORD code=0,size=sizeof(code);
    requireHttp(WinHttpQueryHeaders(request.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                                   WINHTTP_HEADER_NAME_BY_INDEX,&code,&size,WINHTTP_NO_HEADER_INDEX) && code==200);
    const DWORD maxBytes=build?limit:104;
    const ULONGLONG deadline=GetTickCount64()+(build?90000:25000);
    Bytes bytes;
    std::array<BYTE,16384> chunk;
    for(;;) {
        DWORD n=0;
        requireHttp(!stop && GetTickCount64()<deadline &&
                    WinHttpReadData(request.get(),chunk.data(),DWORD(chunk.size()),&n));
        if(!n)break;
        files::check(n<=maxBytes-bytes.size());
        bytes.insert(bytes.end(),chunk.data(),chunk.data()+n);
    }
    return bytes;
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
