#ifndef VSAVEDIALOG_HPP
#define VSAVEDIALOG_HPP

#include <windows.h>
#include <commdlg.h>
#include <string>

/**
 * @brief Utilitar pentru dialogul standard Windows "Save As".
 */
class vSaveFileDialog {
public:
    vSaveFileDialog(const std::wstring& title = L"Save File")
        : m_title(title), m_defExt(L"") {
        // Folosim '|' în loc de '\0' pentru siguranță. La final punem '||'.
        setFilterSafe(L"All Files (*.*)|*.*||");
    }

    /**
     * @brief Setează filtrele folosind '|' (pipe) ca separator.
     * Metoda înlocuiește automat '|' cu caracterul invizibil '\0' necesar pentru Windows API.
     * Ex: L"Nume|*.ext|AltNume|*.alt||"
     */
    void setFilterSafe(std::wstring rawFilter) {
        for (auto& ch : rawFilter) {
            if (ch == L'|') {
                ch = L'\0';
            }
        }
        m_filter = rawFilter;
    }

    // Setează extensia implicită (ex: L"xlsx")
    void setDefaultExtension(const std::wstring& ext) { m_defExt = ext; }

    /**
     * @brief Configurează automat filtrele pentru opțiuni multiple.
     */
    void setExportFilters() {
        // Observă folosirea lui | (pipe) în loc de \0
        setFilterSafe(L"Excel Workbook (*.xlsx)|*.xlsx|CSV File (*.csv)|*.csv|All Files (*.*)|*.*||");
        m_defExt = L"xlsx";
    }

    bool show(HWND parent = nullptr) {
        wchar_t szFile[MAX_PATH] = { 0 };
        OPENFILENAMEW ofn = { 0 };
            ZeroMemory(&ofn, sizeof(ofn));
            
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = parent;
        ofn.lpstrFile = szFile;
        ofn.nMaxFile = sizeof(szFile) / sizeof(wchar_t);
        ofn.lpstrFilter = m_filter.c_str();
        ofn.nFilterIndex = 1;
        ofn.lpstrTitle = m_title.c_str();
        ofn.lpstrDefExt = m_defExt.empty() ? nullptr : m_defExt.c_str();

        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;

        if (GetSaveFileNameW(&ofn)) {
            m_resultPath = szFile;
            return true;
        }
        return false;
    }

    std::wstring getFilePath() const { return m_resultPath; }

private:
    std::wstring m_title;
    std::wstring m_filter; // Aici va fi reținut șirul procesat corect
    std::wstring m_defExt;
    std::wstring m_resultPath;
};

#endif