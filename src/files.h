#pragma once
#include "paint.h"
#include <windows.h>
#include <shlobj.h>
#include <commdlg.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <thread>
#include <atomic>

using Microsoft::WRL::ComPtr;
namespace files {
using namespace paint;
inline void check(bool ok) { if (!ok) throw std::runtime_error("Unable to finish file operation"); }
inline void hr(HRESULT result) { check(SUCCEEDED(result)); }
inline ComPtr<IWICImagingFactory> codec;
inline void setup() {
    hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&codec)));
}
inline wstring title(const wstring& path) {
    auto name=path.substr(path.find_last_of(L"\\/")+1);
    return name.substr(0,name.find_last_of(L'.'));
}
inline bool endsWith(const wstring& path,const wchar_t* suffix) {
    auto n=wcslen(suffix);
    return path.size()>=n && !_wcsicmp(path.c_str()+path.size()-n,suffix);
}
inline bool exists(const wstring& path) {
    return !path.empty() && GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
}
inline wstring dataPath(const wchar_t* file) {
    PWSTR path=nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_CREATE,nullptr,&path))) return {};
    wstring dir=wstring(path)+L"\\Drawdrey";
    CoTaskMemFree(path);
    if (!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return {};
    return dir+L"\\"+file;
}
struct File {
    HANDLE h=INVALID_HANDLE_VALUE;
    File()=default;
    File(const File&)=delete;
    ~File() { close(); }
    void close() { if (h!=INVALID_HANDLE_VALUE) CloseHandle(h); h=INVALID_HANDLE_VALUE; }
    void write(const void* data, DWORD n) {
        DWORD done=0; check(WriteFile(h,data,n,&done,nullptr) && done==n);
    }
    void read(void* data, DWORD n) {
        DWORD done=0; check(ReadFile(h,data,n,&done,nullptr) && done==n);
    }
    void put(U value) { write(&value,4); }
    U get() { U value; read(&value,4); return value; }
};
template<class Func> void replace(const wstring& path,Func func) {
    wstring temp=path+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64())+L".tmp";
    File f;
    f.h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    check(f.h!=INVALID_HANDLE_VALUE);
    try {
        func(f); check(FlushFileBuffers(f.h)!=FALSE); f.close();
        check(MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE);
    } catch (...) { f.close(); DeleteFileW(temp.c_str()); throw; }
}
inline U checksum(const Layer& l) {
    U hash=2166136261u;
    for (U c:l.pixels) hash=(hash^c)*16777619u;
    return hash;
}
// Store runs of three or more equal pixels, leaving textured regions as raw spans.
// A blank 1600 x 1200 layer only needs two words of pixel data.
inline vector<U> pack(const vector<U>& pixels) {
    vector<U> words;
    size_t n=pixels.size(), start=0, i=0;
    auto literal=[&](size_t end) {
        if(end==start)return;
        words.push_back(U(end-start));
        words.insert(words.end(),pixels.data()+start,pixels.data()+end);
    };
    while(i+2<n) {
        U c=pixels[i];
        if(c!=pixels[i+1] || c!=pixels[i+2]) { ++i;continue; }
        literal(i);
        size_t end=i+3;
        while(end<n && pixels[end]==c)++end;
        words.push_back(0x80000000u|U(end-i)); words.push_back(c);
        i=start=end;
        if(words.size()>=n)return {};
    }
    literal(n);
    if(words.size()>=n)return {};
    return words;
}
inline void unpack(const vector<U>& words,vector<U>& result) {
    size_t j=0,i=0;
    while(i<words.size()) {
        U code=words[i++],count=code&0x7fffffffu;
        check(count && count<=result.size()-j && i<words.size());
        if(code>>31) std::fill_n(result.data()+j,count,words[i++]);
        else {
            check(count<=words.size()-i);
            std::copy_n(words.data()+i,count,result.data()+j);
            i+=count;
        }
        j+=count;
    }
    check(j==result.size());
}
inline void save(const Picture& d, const wstring& path) {
    replace(path,[&](File& f) {
        bool locked=std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return l.alphaLock;});
        bool effects=std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return l.clipped || l.mode!=Blend::Normal;});
        f.write("DRAWDREY",8); f.put(effects?4:locked?3:2);
        f.put(d.w); f.put(d.h); f.put(U(d.layers.size())); f.put(d.active); f.put(d.white);
        for (auto& l:d.layers) {
            f.put(l.id); f.put(U(l.visible)|(U(l.alphaLock)<<1)|(U(l.clipped)<<2)|(U(l.mode)<<3)); f.put(l.opacity); f.put(checksum(l));
            auto packed=pack(l.pixels);
            f.put(U(packed.size()));
            const auto& payload=packed.empty()?l.pixels:packed;
            f.write(payload.data(),DWORD(payload.size()*4));
        }
    });
}
inline Picture load(const wstring& path) {
    File f; f.h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    check(f.h!=INVALID_HANDLE_VALUE);
    char magic[8]; f.read(magic,8);
    U version=f.get();
    check(!memcmp(magic,"DRAWDREY",8) && version>=1 && version<=4);
    U w=f.get(),h=f.get(),n=f.get(),active=f.get(),paper=f.get();
    check(Picture::valid(w,h,n) && active<n && paper<=1);
    LARGE_INTEGER size;
    check(GetFileSizeEx(f.h,&size) && size.QuadPart<=32+n*(20+4*w*h));
    LONGLONG expected=32;
    Picture p; p.w=w; p.h=h; p.active=active; p.white=paper!=0;
    p.layers.resize(n);
    for (auto& l:p.layers) {
        U id=f.get(), flags=f.get(), opacity=f.get(), hash=f.get();
        check(id>0 && id<1000000 && flags<=(version==4?(U(Blend::Count)<<3)-1:version==3?3u:1u) && opacity<=255);
        l.id=id; p.nextId=max(p.nextId,l.id+1); l.visible=(flags&1)!=0; l.alphaLock=(flags&2)!=0; l.opacity=opacity;
        l.clipped=(flags&4)!=0; l.mode=Blend(flags>>3);
        l.pixels.resize(p.count());
        U nwords=version==1?0:f.get();
        check(nwords<p.count());
        expected+=(version==1?16:20)+4*(nwords?nwords:w*h);
        check(expected<=size.QuadPart);
        if(nwords) {
            vector<U> words(nwords); f.read(words.data(),nwords*4);
            unpack(words,l.pixels);
        } else f.read(l.pixels.data(),DWORD(p.count()*4));
        check(checksum(l)==hash);
        for (U c:l.pixels) check(max({c&255,(c>>8)&255,(c>>16)&255})<=(c>>24));
    }
    check(expected==size.QuadPart);
    return p;
}
inline Picture importImage(const wstring& path) {
    ComPtr<IWICBitmapDecoder> dec;
    hr(codec->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&dec));
    ComPtr<IWICBitmapFrameDecode> frame; hr(dec->GetFrame(0,&frame));
    U w,h; hr(frame->GetSize(&w,&h));
    check(Picture::valid(w,h,1));
    ComPtr<IWICFormatConverter> converter; hr(codec->CreateFormatConverter(&converter));
    hr(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,
                             nullptr,0,WICBitmapPaletteTypeCustom));
    Picture d=Picture::blank(w,h);
    auto& pixels=d.layers.front().pixels;
    hr(converter->CopyPixels(nullptr,w*4,w*h*4,reinterpret_cast<BYTE*>(pixels.data())));
    d.white=std::all_of(pixels.begin(),pixels.end(),[](U c) { return (c>>24)==255; });
    return d;
}
inline void png(const wstring& path,int w,int h,const U* pixels,int factor=1) {
    check(factor==1 || (factor==8 && Picture::valid(w*8,h*8,1)));
    int outputWidth=w*factor;
    ComPtr<IStream> stream; hr(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
    ComPtr<IWICBitmapEncoder> enc; hr(codec->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc));
    hr(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame; hr(enc->CreateNewFrame(&frame,nullptr));
    hr(frame->Initialize(nullptr)); hr(frame->SetSize(outputWidth,h*factor));
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
    hr(frame->SetPixelFormat(&format)); check(format==GUID_WICPixelFormat32bppBGRA);
    vector<U> row(outputWidth);
    for (int j=0;j<h;j++) {
        for (int i=0;i<w;i++) {
            U c=pixels[j*w+i],a=c>>24;
            if (a && a<255) {
                auto straight=[&](int s) { return ((((c>>s)&255)*255+a/2)/a)<<s; };
                c=(a<<24)|straight(16)|straight(8)|straight(0);
            }
            std::fill_n(row.data()+i*factor,factor,c);
        }
        for(int n=0;n<factor;++n)
            hr(frame->WritePixels(1,outputWidth*4,outputWidth*4,reinterpret_cast<BYTE*>(row.data())));
    }
    hr(frame->Commit()); hr(enc->Commit());
    STATSTG stat{}; hr(stream->Stat(&stat,STATFLAG_NONAME));
    HGLOBAL mem=nullptr; hr(GetHGlobalFromStream(stream.Get(),&mem));
    replace(path,[&](File& f) {
        const void* data=GlobalLock(mem); check(data!=nullptr);
        try { f.write(data,stat.cbSize.LowPart); } catch (...) { GlobalUnlock(mem); throw; }
        GlobalUnlock(mem);
    });
}
enum Dialog { Open, Save, Export, Insert, Reference };
inline wstring choose(HWND owner,Dialog mode,const wstring& initial) {
    wchar_t name[32768]={};
    const bool pngFile=mode==Export,image=mode==Insert || mode==Reference,reading=mode==Open || image;
    auto ext=pngFile || image?L"png":L"drawdrey";
    if (!reading) wcsncpy_s(name,initial.c_str(),_TRUNCATE);
    OPENFILENAMEW of{sizeof(of)};
    of.hwndOwner=owner; of.lpstrFile=name; of.nMaxFile=_countof(name);
    of.lpstrTitle=mode==Reference?L"Open a reference photo":mode==Insert?L"Insert image as a layer":
        mode==Open?L"Open drawing":pngFile?L"Export picture":L"Save drawing with layers";
    of.lpstrFilter=image?L"Images\0*.png;*.jpg;*.jpeg;*.bmp\0":
        mode==Open?L"Drawings and pictures\0*.drawdrey;*.png;*.jpg;*.jpeg;*.bmp\0Drawdrey\0*.drawdrey\0Images\0*.png;*.jpg;*.jpeg;*.bmp\0":
        pngFile?L"PNG image\0*.png\0":L"Drawdrey project\0*.drawdrey\0";
    of.lpstrDefExt=ext;
    of.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY|
        (reading?OFN_FILEMUSTEXIST:OFN_OVERWRITEPROMPT);
    if (reading) return GetOpenFileNameW(&of)?wstring(name):L"";
    if (!GetSaveFileNameW(&of)) return {};
    wstring path=name;
    if (!endsWith(path,(wstring(L".")+ext).c_str())) {
        path+=wstring(L".")+ext;
        if (exists(path) && MessageBoxW(owner,(L"Replace "+path+L"?").c_str(),L"Drawdrey",
                                         MB_YESNO|MB_ICONQUESTION)!=IDYES) return {};
    }
    return path;
}

// A recovery snapshot never writes to the user's chosen project file.
struct Recovery {
    wstring path;
    std::thread worker;
    std::atomic<int> status{0};
    uint64_t revision=0;
    void wait() { if (worker.joinable()) worker.join(); }
    ~Recovery() { wait(); }
    void clear() {
        wait(); revision=0; status=0;
        if (!path.empty()) DeleteFileW(path.c_str());
    }
    void start(const Document& d) {
        if (path.empty() || revision==d.state || status==1) return;
        wait(); revision=d.state;
        try {
            status=1;
            worker=std::thread([this,copy=Picture(d)] {
                try { save(copy,path); status=2; } catch (...) { status=-1; }
            });
        } catch (...) { status=-1; }
    }
};
} // namespace files
