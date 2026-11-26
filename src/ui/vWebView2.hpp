#ifndef VWEBVIEW2_HPP
#define VWEBVIEW2_HPP

#pragma once

#include "vContainer.hpp"
#include <string>
#include <wrl.h>
#include <WebView2.h>

class vWebView2 : public vContainer {
private:
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
    Microsoft::WRL::ComPtr<ICoreWebView2> m_webView;
    std::wstring m_pendingHtmlOrUrl;
    std::wstring runtimeFolder;

    static ATOM s_webViewClassAtom;
    static ATOM registerWebViewClass(HINSTANCE hInstance);

public:
    vWebView2(HINSTANCE hInstance, const std::string& id, int x, int y, int width, int height, EventDispatcher& dispatcher);
    virtual ~vWebView2() = default;

    void create(HWND parent) override;
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;

    // Metode specifice pentru manual
    void navigate(const std::wstring& url);
    void navigateToString(const std::wstring& htmlContent);

    // Acces direct la ICrypt/WebView dacă ai nevoie
    ICoreWebView2* getWebView() const { return m_webView.Get(); }

    void scale(int newDpi) override {
        vContainer::scale(newDpi);
    }
    
    void resize(int x, int y, int width, int height);
};

#endif