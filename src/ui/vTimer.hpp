#ifndef VTIMER_HPP
#define VTIMER_HPP

#pragma once

#include "vControl.hpp"
#include <functional>

class vTimer : public vControl {
private:
    int m_intervalMs;
    bool m_isRunning = false;
    UINT_PTR m_timerId = 1;
    std::function<void()> m_onTimerCallback = nullptr;

public:
    // Constructor
    explicit vTimer(HINSTANCE hInstance, const std::string& id, int intervalMs, EventDispatcher& dispatcher);
    virtual ~vTimer();

    // Suprascriem crearea (va crea o fereastră ascunsă/helper pentru a primi WM_TIMER)
    void create(HWND parent) override;

    // Gestionarea mesajelor WinAPI (prinde WM_TIMER)
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;

    // Controlul timer-ului
    void start();
    void stop();
    void setInterval(int intervalMs);

    int getInterval() const { return m_intervalMs; }
    bool isRunning() const { return m_isRunning; }

    // Setează callback-ul direct (onTimer)
    void setOnTimer(std::function<void()> callback) {
        m_onTimerCallback = callback;
    }
};

#endif // VTIMER_HPP