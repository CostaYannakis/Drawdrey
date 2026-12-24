#pragma once
#include "graphics.h"
#include "update.h"
#include <xmllite.h>
#include <shlwapi.h>
#include <mutex>
#pragma comment(lib,"xmllite.lib")
#pragma comment(lib,"shlwapi.lib")

namespace references {
using namespace paint;
using files::hr;
using files::check;
using Bytes=vector<BYTE>;
constexpr int maxResults=6;
constexpr DWORD maxImage=8*1024*1024;

struct Photo {
    int w=0,h=0;
    vector<U> pixels;
    wstring title;
    DWORD page=0;
    bool google=false;
    ComPtr<ID2D1Bitmap> bitmap;
};
using Image=std::shared_ptr<Photo>;

inline Image decode(IWICImagingFactory* factory,IWICBitmapSource* source,const wstring& title,DWORD page=0) {
    UINT w=0,h=0;
    hr(source->GetSize(&w,&h));
    check(w && h && w<=16384 && h<=16384 && uint64_t(w)*h<=64000000);
    // A reference is only a preview. Limit memory independently of the canvas.
    ComPtr<IWICBitmapScaler> scaled;
    UINT side=page?960:2048;
    if(max(w,h)>side) {
        UINT longest=max(w,h);
        w=max(1u,w*side/longest);h=max(1u,h*side/longest);
        hr(factory->CreateBitmapScaler(&scaled));
        hr(scaled->Initialize(source,w,h,WICBitmapInterpolationModeFant));
        source=scaled.Get();
    }
    auto image=std::make_shared<Photo>();
    image->title=title;image->page=page;image->w=w;image->h=h;
    image->pixels.resize(size_t(w)*h);
    ComPtr<IWICFormatConverter> converter;
    hr(factory->CreateFormatConverter(&converter));
    hr(converter->Initialize(source,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,
        nullptr,0,WICBitmapPaletteTypeCustom));
    hr(converter->CopyPixels(nullptr,w*4,w*h*4,reinterpret_cast<BYTE*>(image->pixels.data())));
    return image;
}
inline Image fromDecoder(IWICImagingFactory* factory,IWICBitmapDecoder* decoder,const wstring& title,DWORD page=0) {
    ComPtr<IWICBitmapFrameDecode> frame;
    hr(decoder->GetFrame(0,&frame));
    return decode(factory,frame.Get(),title,page);
}
inline Image fromFile(const wstring& path) {
    ComPtr<IWICBitmapDecoder> decoder;
    hr(files::codec->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder));
    return fromDecoder(files::codec.Get(),decoder.Get(),files::title(path));
}
inline Image fromBytes(IWICImagingFactory* factory,const BYTE* data,UINT size,const wstring& title,DWORD page=0) {
    check(size && data);
    ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(data,size));check(stream!=nullptr);
    ComPtr<IWICBitmapDecoder> decoder;
    hr(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder));
    return fromDecoder(factory,decoder.Get(),title,page);
}
inline Image fromClipboard(HWND owner) {
    check(OpenClipboard(owner)!=FALSE);
    struct Close { ~Close(){ CloseClipboard(); } } close;
    // Browsers commonly offer PNG plus a flattened Windows bitmap.
    UINT fmt=RegisterClipboardFormatW(L"PNG");
    if(fmt && IsClipboardFormatAvailable(fmt)) {
        HGLOBAL block=GetClipboardData(fmt);
        SIZE_T n=block?GlobalSize(block):0;
        if(n && n<=32*1024*1024) {
            auto bytes=static_cast<const BYTE*>(GlobalLock(block));
            if(bytes) {
                struct Unlock { HGLOBAL h; ~Unlock(){GlobalUnlock(h);} } unlock{block};
                try {return fromBytes(files::codec.Get(),bytes,UINT(n),L"Clipboard image");}
                catch(const std::exception&) {} // Try CF_BITMAP below.
            }
        }
    }
    HBITMAP bitmap=static_cast<HBITMAP>(GetClipboardData(CF_BITMAP));check(bitmap!=nullptr);
    ComPtr<IWICBitmap> source;
    hr(files::codec->CreateBitmapFromHBITMAP(bitmap,nullptr,WICBitmapIgnoreAlpha,&source));
    return decode(files::codec.Get(),source.Get(),L"Clipboard image");
}
inline wstring encode(const wstring& term) {
    check(!term.empty() && term.size()<=128);
    char bytes[512];
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,term.data(),int(term.size()),bytes,sizeof(bytes),nullptr,nullptr);
    check(n>0);
    constexpr wchar_t hex[]=L"0123456789ABCDEF";
    wstring result;
    for(int i=0;i<n;++i) {
        BYTE c=BYTE(bytes[i]);
        if((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') ||
           c=='-' || c=='_' || c=='.' || c=='~')result+=wchar_t(c);
        else {result+=L'%';result+=hex[c>>4];result+=hex[c&15];}
    }
    return result;
}
struct Match { DWORD page=0,rank=0;wstring title,path; };
inline wstring attribute(IXmlReader* xml,const wchar_t* name) {
    if(xml->MoveToAttributeByName(name,nullptr)!=S_OK)return {};
    const wchar_t* text=nullptr;UINT count=0;
    hr(xml->GetValue(&text,&count));wstring result(text,count);
    hr(xml->MoveToElement());return result;
}
inline vector<Match> matches(const Bytes& xml) {
    ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(xml.data(),UINT(xml.size())));check(stream!=nullptr);
    ComPtr<IXmlReader> reader;hr(CreateXmlReader(IID_PPV_ARGS(&reader),nullptr));
    hr(reader->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit));
    hr(reader->SetInput(stream.Get()));
    vector<Match> list;
    XmlNodeType node;
    Match current;
    HRESULT result;
    while((result=reader->Read(&node))==S_OK) {
        if(node!=XmlNodeType_Element)continue;
        const wchar_t* name=nullptr;hr(reader->GetLocalName(&name,nullptr));
        if(!wcscmp(name,L"error"))check(false);
        if(!wcscmp(name,L"page")) {
            current.title=attribute(reader.Get(),L"title");
            current.page=wcstoul(attribute(reader.Get(),L"pageid").c_str(),nullptr,10);
            current.rank=wcstoul(attribute(reader.Get(),L"index").c_str(),nullptr,10);
        } else if(!wcscmp(name,L"thumbnail") && current.page) {
            wstring url=attribute(reader.Get(),L"source");
            constexpr wchar_t host[]=L"https://upload.wikimedia.org";
            if(url.size()<2048 && url.rfind(L"https://upload.wikimedia.org/wikipedia/",0)==0 &&
               url.find_first_of(L"\\\r\n")==wstring::npos) {
                current.path=url.substr(_countof(host)-1);
                list.push_back(current);
            }
            current={};
        }
    }
    hr(result);
    std::sort(list.begin(),list.end(),[](auto& a,auto& b){return a.rank<b.rank;});
    return list;
}

// Only user-submitted search terms and thumbnail paths go to the network.
// The search worker owns its WIC factory and never touches a drawing or HWND.
struct Search {
    std::thread worker;
    std::atomic<bool> stop{false},done{false};
    std::mutex lock;
    vector<Image> pending;
    bool failed=false;
    ~Search(){stop=true;if(worker.joinable())worker.join();}
    bool busy() const {return worker.joinable();}
    Bytes get(HINTERNET connection,const wstring& path,DWORD limit) {
        check(!stop);
        updates::HttpHandle req(WinHttpOpenRequest(connection,L"GET",path.c_str(),nullptr,
            WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE));
        DWORD disable=WINHTTP_DISABLE_AUTHENTICATION|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS;
        check(req && WinHttpSetOption(req.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable)));
        check(WinHttpSendRequest(req.get(),WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0) &&
              WinHttpReceiveResponse(req.get(),nullptr));
        DWORD status=0,length=sizeof(status);
        check(WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,&status,&length,WINHTTP_NO_HEADER_INDEX) && status==200);
        Bytes data;
        std::array<BYTE,16384> chunk;
        auto until=GetTickCount64()+10000;
        while(!stop && GetTickCount64()<until) {
            DWORD n=0;check(WinHttpReadData(req.get(),chunk.data(),DWORD(chunk.size()),&n)!=FALSE);
            if(!n)return data;
            check(n<=limit-data.size());
            data.insert(data.end(),chunk.data(),chunk.data()+n);
        }
        throw std::runtime_error("Reference search stopped");
    }
    void run(const wstring& term) {
        using updates::HttpHandle;
        HttpHandle session(WinHttpOpen(L"Drawdrey/" DRAWDREY_VERSION L" (https://github.com/CostaYannakis/Drawdrey)",
            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
        check(session && WinHttpSetTimeouts(session.get(),3000,3500,3500,5000));
        HttpHandle wiki(WinHttpConnect(session.get(),L"en.wikipedia.org",INTERNET_DEFAULT_HTTPS_PORT,0));
        HttpHandle uploads(WinHttpConnect(session.get(),L"upload.wikimedia.org",INTERNET_DEFAULT_HTTPS_PORT,0));
        check(wiki && uploads);
        auto path=L"/w/api.php?action=query&generator=search&gsrnamespace=0&gsrlimit=12&prop=pageimages"
                  L"&pithumbsize=800&pilicense=any&format=xml&gsrsearch="+encode(term);
        auto hits=matches(get(wiki.get(),path,256*1024));
        ComPtr<IWICImagingFactory> factory;
        hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
        int count=0;
        auto until=GetTickCount64()+22000;
        for(const auto& hit:hits) {
            if(stop || count>=maxResults || GetTickCount64()>=until)break;
            try {
                auto bytes=get(uploads.get(),hit.path,maxImage);
                Image image=fromBytes(factory.Get(),bytes.data(),UINT(bytes.size()),hit.title,hit.page);
                std::lock_guard<std::mutex> guard(lock);
                pending.push_back(std::move(image));++count;
            } catch(const std::exception&) {} // Skip an unavailable or unsupported thumbnail.
        }
        if(!hits.empty() && !count)failed=true;
    }
    void start(wstring term) {
        check(!busy());
        done=false;stop=false;failed=false;pending.clear();
        worker=std::thread([this,term=std::move(term)]{
            HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            try {hr(init);run(term);}catch(...){failed=true;}
            if(SUCCEEDED(init))CoUninitialize();
            done=true;
        });
    }
    bool poll(vector<Image>& photos) {
        if(!busy())return false;
        bool finished=done;
        if(finished)worker.join();
        std::lock_guard<std::mutex> guard(lock);
        bool changed=finished || !pending.empty();
        if(!stop)photos.insert(photos.end(),pending.begin(),pending.end());
        pending.clear();
        return changed;
    }
};
} // namespace references

namespace ui {
struct ReferencePane {
    bool open=false,browsing=true;
    float fraction=.28f,zoom=1,dx=0,dy=0;
    R field{},frame{};
    HWND edit=nullptr;
    HFONT font=nullptr;
    int fontHeight=0;
    wstring term,lastTerm,queued;
    references::Search search;
    vector<references::Image> results;
    references::Image photo;
    ~ReferencePane(){if(font)DeleteObject(font);}
    void discard() {
        if(photo)photo->bitmap.Reset();
        for(auto& image:results)image->bitmap.Reset();
    }
    void resetView(){zoom=1;dx=dy=0;}
    void pin(references::Image image) {
        photo=std::move(image);open=true;browsing=false;resetView();
    }
    void clear() {
        search.stop=true;queued.clear();results.clear();photo.reset();browsing=true;
        term.clear();lastTerm.clear();resetView();
    }
    void find() {
        lastTerm=term;results.clear();browsing=true;
        if(search.busy()) {search.stop=true;queued=term;}
        else search.start(term);
    }
    bool poll() {
        bool changed=search.poll(results);
        if(!search.busy() && !queued.empty()) {search.start(std::move(queued));queued.clear();}
        return changed;
    }
    R destination() {
        float scale=zoom*min(width(frame)/photo->w,height(frame)/photo->h);
        float w=photo->w*scale,h=photo->h*scale;
        float x=max(0.f,(w-width(frame))/2),y=max(0.f,(h-height(frame))/2);
        dx=clamp(dx,-x,x);dy=clamp(dy,-y,y);
        return rect(mx(frame)+dx-w/2,my(frame)+dy-h/2,w,h);
    }
    void magnify(float factor,float x,float y) {
        if(!photo || browsing)return;
        float old=zoom;
        zoom=clamp(zoom*factor,1.f,16.f);
        dx=x-mx(frame)+(dx-x+mx(frame))*zoom/old;
        dy=y-my(frame)+(dy-y+my(frame))*zoom/old;
        destination();
    }
};
}
