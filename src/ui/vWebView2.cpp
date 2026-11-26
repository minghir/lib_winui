#include "vWebView2.hpp"
#include "vApp.hpp"
#include "ConsoleManager.hpp"
#include <WebView2EnvironmentOptions.h>

ATOM vWebView2::s_webViewClassAtom = 0;

vWebView2::vWebView2(HINSTANCE hInstance, const std::string& id, int x, int y, int width, int height, EventDispatcher& dispatcher)
    : vContainer(hInstance, id, x, y, width, height, dispatcher) {
    runtimeFolder = vApp::getAppInstance()->getAppSubPath(L"runtime\\webview2_runtime\\Microsoft.WebView2.FixedVersionRuntime.156.0.4314.58.x86");

    if (s_webViewClassAtom == 0) {
        s_webViewClassAtom = registerWebViewClass(hInstance);
    }
}

ATOM vWebView2::registerWebViewClass(HINSTANCE hInstance) {
    WNDCLASSEXW wc = { 0 };
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = vControl::StaticWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"VWebView2Class";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;

    ATOM atom = RegisterClassExW(&wc);
    if (atom == 0) {
        ConsoleManager::getInstance().log(L"[ERROR] Failed to register VWebView2Class.");
    }
    return atom;
}

void vWebView2::create(HWND parent) {
    if (!parent) return;

    // Creăm fereastra folosind clasa înregistrată, exact ca un vPanel
    m_handle = CreateWindowExW(
        WS_EX_CONTROLPARENT,
        MAKEINTATOM(s_webViewClassAtom),
        nullptr,
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        m_x, m_y, m_width, m_height,
        parent,
        (HMENU)(uintptr_t)getWin32Id(),
        m_hInstance,
        this
    );

    if (!m_handle) return;

    // Propagăm crearea către controalele copil (dacă vei adăuga butoane în el)
    for (auto& pair : m_children) {
        vControl* child = pair.second.get();
        if (child) {
            child->create(m_handle);
            m_controlsByWin32Id[child->getWin32Id()] = child;
        }
    }

    applyLayout();

    // Definim folderul local pentru cache/profile
    std::wstring userDataFolder = vApp::getAppInstance()->getAppSubPath(L"runtime\\webview2_data");

    // Inițializarea asincronă WebView2
    CreateCoreWebView2EnvironmentWithOptions(
        runtimeFolder.c_str(),
        userDataFolder.c_str(),
        nullptr,
        Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(result)) {
                    ConsoleManager::getInstance().log(L"[ERROR] vWebView2: Nu s-a putut crea mediu WebView2!");
                    return result;
                }

                env->CreateCoreWebView2Controller(m_handle,
                    Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [this](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                            if (controller != nullptr) {
                                m_controller = controller;
                                m_controller->get_CoreWebView2(&m_webView);

                                // Mapăm folderul docs la domeniul virtual local
                                if (m_webView) {
                                    std::wstring docsPath = vApp::getAppInstance()->getAppSubPath(L"docs");
                                    Microsoft::WRL::ComPtr<ICoreWebView2_3> webView2_3;
                                    if (SUCCEEDED(m_webView.As(&webView2_3))) {
                                        webView2_3->SetVirtualHostNameToFolderMapping(
                                            L"appassets.local",
                                            docsPath.c_str(),
                                            COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW
                                        );
                                    }
                                }

                                // Setăm dimensiunile inițiale pe client area
                                RECT rect;
                                GetClientRect(m_handle, &rect);
                                m_controller->put_Bounds(rect);

                                if (!m_pendingHtmlOrUrl.empty()) {
                                    if (m_pendingHtmlOrUrl.rfind(L"http", 0) == 0 || m_pendingHtmlOrUrl.rfind(L"file", 0) == 0) {
                                        m_webView->Navigate(m_pendingHtmlOrUrl.c_str());
                                    }
                                    else {
                                        m_webView->NavigateToString(m_pendingHtmlOrUrl.c_str());
                                    }
                                }
                            }
                            return S_OK;
                        }).Get());
                return S_OK;
            }).Get());
}

LRESULT vWebView2::handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SIZE: {
        // 1. Lăsăm containerul să își aranjeze copiii (butoanele de sus/jos, dacă le ai)
        vContainer::handleMessage(hwnd, msg, wParam, lParam);

        // 2. Redimensionăm motorul WebView2 să ocupe zona client curentă
        if (m_controller) {
            RECT rect;
            GetClientRect(hwnd, &rect);
            m_controller->put_Bounds(rect);
        }
        return 0;
    }
    }

    return vContainer::handleMessage(hwnd, msg, wParam, lParam);
}

void vWebView2::navigate(const std::wstring& url) {
    if (m_webView) {
        m_webView->Navigate(url.c_str());
    }
    else {
        m_pendingHtmlOrUrl = url;
    }
}

void vWebView2::navigateToString(const std::wstring& htmlContent) {
    if (m_webView) {
        m_webView->NavigateToString(htmlContent.c_str());
    }
    else {
        m_pendingHtmlOrUrl = htmlContent;
    }
}

void vWebView2::resize(int x, int y, int width, int height) {
    m_x = x;
    m_y = y;
    m_width = width;
    m_height = height;

    if (m_handle) {
        SetWindowPos(m_handle, nullptr, x, y, width, height, SWP_NOZORDER);
    }
}