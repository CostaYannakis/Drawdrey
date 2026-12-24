#pragma once
#include "reference.h"
#include <WebView2.h>
#include <wrl/event.h>
#pragma comment(lib,"WebView2LoaderStatic.lib")
#pragma comment(lib,"version.lib")

namespace references {
using Microsoft::WRL::Callback;

inline wstring googleImagesUrl(const wstring& term) {
    return L"https://www.google.com/search?udm=2&safe=active&q="+encode(term);
}
inline bool resultsPage(const wstring& uri) {
    return uri.rfind(L"https://www.google.com/search?",0)==0;
}
inline wstring takeString(LPWSTR value) {
    std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> holder(value,CoTaskMemFree);
    return value?value:L"";
}

// Only the picture the user actually taps can be returned to the app. No
// selectors tied to Google's changing class names, no crawl or background fetch.
inline constexpr wchar_t pickImage[]=LR"js(
(() => {
    if (window !== top || location.origin !== 'https://www.google.com' || location.pathname !== '/search') return;
    window.addEventListener('click', event => {
        if (!event.isTrusted || event.button !== 0 || event.ctrlKey || event.shiftKey) return;
        const x = event.clientX, y = event.clientY;
        let image;
        for (const node of event.composedPath()) {
            if (!(node instanceof Element) || node === document.body) break;
            if (node.clientWidth > innerWidth * .95 && node.clientHeight > innerHeight) break;
            const images = node instanceof HTMLImageElement ? [node] : node.querySelectorAll('img');
            if (images.length > 12) break;
            image = Array.from(images).find(img => {
                const b = img.getBoundingClientRect();
                return b.width >= 65 && b.height >= 65 && img.naturalWidth > 16 && img.naturalHeight > 16 &&
                    x >= b.left && x <= b.right && y >= b.top && y <= b.bottom;
            });
            if (image) break;
        }
        if (!image) return;
        event.preventDefault();
        event.stopImmediatePropagation();
        const query = (new URL(location.href).searchParams.get('q') || '').slice(0,128).replace(/[\x00-\x1f]/g,' ');
        // Show the selected picture by itself, without badges or a cropped
        // aspect ratio. The host takes a preview of this WebView only.
        const sheet = document.createElement('div');
        sheet.style.cssText = 'position:fixed;inset:0;z-index:2147483647;display:grid;place-items:center;background:#1a1b1e';
        const canvas = document.createElement('canvas');
        const scale = Math.min(1, 1280 / Math.max(image.naturalWidth, image.naturalHeight));
        canvas.width = Math.max(1, Math.round(image.naturalWidth * scale));
        canvas.height = Math.max(1, Math.round(image.naturalHeight * scale));
        canvas.getContext('2d').drawImage(image,0,0,canvas.width,canvas.height);
        canvas.style.cssText = 'display:block;background:white;max-width:98vw;max-height:98vh;width:auto;height:auto';
        sheet.appendChild(canvas);
        document.documentElement.appendChild(sheet);
        setTimeout(() => {
            const b = canvas.getBoundingClientRect();
            const box = [b.left,b.top,b.right,b.bottom,innerWidth,innerHeight].map(Math.round).join(' ');
            window.chrome.webview.postMessage(query + '\n' + box);
        },100);
        setTimeout(() => sheet.remove(),2500);
    },true);
})();
)js";

// A temporary, private WebView. Callbacks run on the window's STA and only keep
// weak references. Closing the search while the runtime starts is safe.
struct GoogleImages : std::enable_shared_from_this<GoogleImages> {
    HWND owner=nullptr;
    RECT bounds{};
    wstring term;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> view;
    Image picked;
    bool loaded=false,failed=false,back=false;
    const wchar_t* hint=L"Opening Google Images…";

    ~GoogleImages(){if(controller)controller->Close();}
    void changed(){if(owner)InvalidateRect(owner,nullptr,FALSE);}
    void fail() {
        failed=true;
        if(controller)controller->put_IsVisible(FALSE);
        changed();
    }
    void retry() {
        hint=L"Try another image, or right-click → Copy image → Paste image";
        changed();
    }
    void cropPreview(const wstring& data,const wstring& label) {
        int left,top,right,bottom,w,h;
        check(data.size()<80 && swscanf_s(data.c_str(),L"%d %d %d %d %d %d",
            &left,&top,&right,&bottom,&w,&h)==6 && w>0 && h>0);
        ComPtr<IStream> stream;hr(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
        auto weak=weak_from_this();
        auto ready=Callback<ICoreWebView2CapturePreviewCompletedHandler>(
            [=](HRESULT result)->HRESULT {
                if(auto self=weak.lock())try {
                    hr(result);hr(stream->Seek({},STREAM_SEEK_SET,nullptr));
                    ComPtr<IWICBitmapDecoder> decoder;
                    hr(files::codec->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder));
                    ComPtr<IWICBitmapFrameDecode> frame;
                    hr(decoder->GetFrame(0,&frame));
                    UINT pw=0,ph=0;hr(frame->GetSize(&pw,&ph));
                    check(pw<=16384 && ph<=16384);
                    auto px=[&](int x){return int(int64_t(clamp(x,0,w))*pw/w);};
                    auto py=[&](int y){return int(int64_t(clamp(y,0,h))*ph/h);};
                    WICRect clip{px(left),py(top),px(right)-px(left),py(bottom)-py(top)};
                    check(clip.Width>8 && clip.Height>8);
                    ComPtr<IWICBitmapClipper> part;hr(files::codec->CreateBitmapClipper(&part));
                    hr(part->Initialize(frame.Get(),&clip));
                    self->picked=decode(files::codec.Get(),part.Get(),label);
                    self->picked->google=true;
                }catch(...){self->retry();}
                return S_OK;
            });
        hr(view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG,stream.Get(),ready.Get()));
    }
    void receive(ICoreWebView2WebMessageReceivedEventArgs* args) {
        LPWSTR value=nullptr;hr(args->get_Source(&value));
        auto uri=takeString(value);
        value=nullptr;hr(view->get_Source(&value));
        if(takeString(value)!=uri || !resultsPage(uri) || picked)return;
        value=nullptr;hr(args->TryGetWebMessageAsString(&value));
        auto message=takeString(value);
        auto split=message.find(L'\n');
        check(split<=128 && message.size()<210);
        cropPreview(message.substr(split+1),split?message.substr(0,split):term);
    }
    void resize(RECT next) {
        if(EqualRect(&bounds,&next))return;
        bounds=next;
        if(controller)controller->put_Bounds(bounds);
    }
    void start(HWND parent,const wstring& query,const wstring& folder) {
        owner=parent;term=query;
        if(!owner || folder.empty()){fail();return;}
        auto weak=weak_from_this();
        auto ready=Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [weak](HRESULT result,ICoreWebView2Environment* env)->HRESULT {
                if(auto self=weak.lock())try {
                    hr(result);check(env!=nullptr);
                    ComPtr<ICoreWebView2Environment10> env10;
                    hr(env->QueryInterface(IID_PPV_ARGS(&env10)));
                    ComPtr<ICoreWebView2ControllerOptions> options;
                    hr(env10->CreateCoreWebView2ControllerOptions(&options));
                    hr(options->put_IsInPrivateModeEnabled(TRUE));
                    auto complete=Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [weak](HRESULT status,ICoreWebView2Controller* ctrl)->HRESULT {
                            if(auto page=weak.lock())try {
                                hr(status);check(ctrl!=nullptr);page->attach(ctrl);
                            }catch(...){page->fail();}
                            else if(ctrl)ctrl->Close();
                            return S_OK;
                        });
                    hr(env10->CreateCoreWebView2ControllerWithOptions(self->owner,options.Get(),complete.Get()));
                }catch(...){self->fail();}
                return S_OK;
            });
        if(FAILED(CreateCoreWebView2EnvironmentWithOptions(nullptr,folder.c_str(),nullptr,ready.Get())))fail();
    }
    void attach(ICoreWebView2Controller* ctrl) {
        controller=ctrl;
        hr(ctrl->put_Bounds(bounds));
        hr(ctrl->get_CoreWebView2(&view));
        ComPtr<ICoreWebView2Settings> settings;
        hr(view->get_Settings(&settings));
        hr(settings->put_AreHostObjectsAllowed(FALSE));
        hr(settings->put_AreDevToolsEnabled(FALSE));
        hr(settings->put_IsStatusBarEnabled(FALSE));
        hr(settings->put_AreDefaultScriptDialogsEnabled(FALSE));
        ComPtr<ICoreWebView2Settings4> preferences;
        hr(settings.As(&preferences));
        hr(preferences->put_AreBrowserAcceleratorKeysEnabled(FALSE));
        hr(preferences->put_IsPasswordAutosaveEnabled(FALSE));
        hr(preferences->put_IsGeneralAutofillEnabled(FALSE));
        ComPtr<ICoreWebView2Controller4> ctrl4;
        if(SUCCEEDED(controller.As(&ctrl4)))ctrl4->put_AllowExternalDrop(FALSE);
        auto weak=weak_from_this();
        EventRegistrationToken token{};
        hr(view->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* args)->HRESULT {
                LPWSTR value=nullptr;
                args->get_Uri(&value);
                auto uri=takeString(value);
                if(!resultsPage(uri) && uri.rfind(L"https://consent.google.com/",0)!=0)
                    args->put_Cancel(TRUE);
                return S_OK;
            }).Get(),&token));
        hr(view->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [](ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* args){return args->put_Handled(TRUE);}
            ).Get(),&token));
        hr(view->add_PermissionRequested(Callback<ICoreWebView2PermissionRequestedEventHandler>(
            [](ICoreWebView2*,ICoreWebView2PermissionRequestedEventArgs* args){
                return args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
            }).Get(),&token));
        ComPtr<ICoreWebView2_4> web4;
        hr(view.As(&web4));
        hr(web4->add_DownloadStarting(Callback<ICoreWebView2DownloadStartingEventHandler>(
            [](ICoreWebView2*,ICoreWebView2DownloadStartingEventArgs* args){return args->put_Cancel(TRUE);}
            ).Get(),&token));
        hr(view->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
            [weak](ICoreWebView2*,ICoreWebView2NavigationCompletedEventArgs* args)->HRESULT {
                if(auto self=weak.lock()) {
                    BOOL success=FALSE;args->get_IsSuccess(&success);
                    if(success) {
                        self->loaded=true;
                        self->hint=L"Tap an image to pin it beside your drawing";
                        self->changed();
                    } else if(!self->loaded)self->fail();
                }
                return S_OK;
            }).Get(),&token));
        hr(view->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>(
            [weak](ICoreWebView2*,ICoreWebView2ProcessFailedEventArgs*)->HRESULT {
                if(auto self=weak.lock())self->fail();
                return S_OK;
            }).Get(),&token));
        hr(controller->add_AcceleratorKeyPressed(Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>(
            [weak](ICoreWebView2Controller*,ICoreWebView2AcceleratorKeyPressedEventArgs* args)->HRESULT {
                UINT key=0;args->get_VirtualKey(&key);
                if(key==VK_ESCAPE) {
                    args->put_Handled(TRUE);
                    if(auto self=weak.lock())self->back=true;
                }
                return S_OK;
            }).Get(),&token));
        hr(view->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [weak](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* args)->HRESULT {
                if(auto self=weak.lock())try {self->receive(args);}catch(...){self->retry();}
                return S_OK;
            }).Get(),&token));
        auto scriptReady=Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>(
            [weak](HRESULT status,LPCWSTR)->HRESULT {
                if(auto self=weak.lock())try {
                    hr(status);hr(self->view->Navigate(googleImagesUrl(self->term).c_str()));
                }catch(...){self->fail();}
                return S_OK;
            });
        hr(view->AddScriptToExecuteOnDocumentCreated(pickImage,scriptReady.Get()));
    }
};
}
