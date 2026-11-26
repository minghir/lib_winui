#include "vTimer.hpp"
#include "vApp.hpp"
#include "ConsoleManager.hpp"

// Subclass proc intern pentru fereastra ascunsă a timer-ului
static LRESULT CALLBACK TimerSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    vTimer* timer = reinterpret_cast<vTimer*>(dwRefData);
    if (timer) {
        return timer->handleMessage(hWnd, uMsg, wParam, lParam);
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

vTimer::vTimer(HINSTANCE hInstance, const std::string& id, int intervalMs, EventDispatcher& dispatcher)
    : vControl(hInstance, id, dispatcher), m_intervalMs(intervalMs) {
    m_ControlType = ControlType::Unknown;
}

vTimer::~vTimer() {
    stop();
}

void vTimer::create(HWND parent) {
    if (m_handle) return;

    // Dacă nu avem un părinte explicit, îl legăm de fereastra principală a aplicației
    HWND hWndParent = parent ? parent : vApp::getAppInstance()->getMainWindow();

    // Creăm un control static ascuns care va primi mesajele WM_TIMER
    m_handle = CreateWindowEx(
        0, L"STATIC", L"vTimerWindow", WS_CHILD,
        0, 0, 0, 0,
        hWndParent, (HMENU)(uintptr_t)getWin32Id(), m_hInstance, this
    );

    if (m_handle) {
        SetWindowSubclass(m_handle, TimerSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
    }
}

LRESULT vTimer::handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_TIMER) {
        if (wParam == m_timerId) {
            // 1. Apelăm callback-ul direct (dacă a fost setat cu setOnTimer)
            if (m_onTimerCallback) {
                m_onTimerCallback();
            }

            // 2. Dispecerizăm și prin EventDispatcher (stilul aplicației tale: .on("timer", ...))
            //getEventDispatcher().dispatch("timer", m_id);
        }
        return 0;
    }
    return vControl::handleMessage(hwnd, msg, wParam, lParam);
}

void vTimer::start() {
    if (!m_handle) {
        create(nullptr);
    }

    if (m_handle && !m_isRunning) {
        SetTimer(m_handle, m_timerId, m_intervalMs, NULL);
        m_isRunning = true;
        // LOG_DEBUG(L"[vTimer] Timer pornit: " + str_to_wstr(m_id) + L" (Interval: " + std::to_wstring(m_intervalMs) + L"ms)");
    }
}

void vTimer::stop() {
    if (m_handle && m_isRunning) {
        KillTimer(m_handle, m_timerId);
        m_isRunning = false;
        // LOG_DEBUG(L"[vTimer] Timer oprit: " + str_to_wstr(m_id));
    }
}

void vTimer::setInterval(int intervalMs) {
    m_intervalMs = intervalMs;
    if (m_isRunning && m_handle) {
        KillTimer(m_handle, m_timerId);
        SetTimer(m_handle, m_timerId, m_intervalMs, NULL);
    }
}