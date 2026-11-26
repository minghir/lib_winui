#ifndef VFOLDERSELECTDIALOG_HPP
#define VFOLDERSELECTDIALOG_HPP

#include <windows.h>
#include <shlobj.h>
#include <string>

/**
 * @brief Utilitar pentru dialogul standard Windows de selectare a folderelor.
 */
class vFolderSelectDialog {
public:
    vFolderSelectDialog(const std::wstring& title = L"Selectează folderul de destinație")
        : m_title(title) {}

    bool show(HWND parent = nullptr) {
        wchar_t szPath[MAX_PATH] = { 0 };

        BROWSEINFOW bi = { 0 };
        bi.hwndOwner = parent;
        bi.lpszTitle = m_title.c_str();
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;

        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl != nullptr) {
            if (SHGetPathFromIDListW(pidl, szPath)) {
                m_resultPath = szPath;

                // Eliberăm memoria alocată de Shell API
                IMalloc* imalloc = nullptr;
                if (SUCCEEDED(SHGetMalloc(&imalloc)) && imalloc) {
                    imalloc->Free(pidl);
                    imalloc->Release();
                }
                return true;
            }

            IMalloc* imalloc = nullptr;
            if (SUCCEEDED(SHGetMalloc(&imalloc)) && imalloc) {
                imalloc->Free(pidl);
                imalloc->Release();
            }
        }
        return false;
    }

    std::wstring getFolderPath() const { return m_resultPath; }

private:
    std::wstring m_title;
    std::wstring m_resultPath;
};

#endif