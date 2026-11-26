
#include "vDbApp.hpp"
#include "ConsoleManager.hpp"
#include "FontManager.hpp"
#include "../odbcConnection.hpp"
#include "vPanel.hpp"
#include "vLabel.hpp"
#include "vDbFilteredGrid.hpp"
#include "vDbComboBox.hpp"

// vApp este clasa de bază. Ea nu ar trebui să conțină logică specifică de UI,
// ci doar scheletul aplicației. Logica UI ar trebui să fie în vDbApp sau într-o clasă derivată.

vDbApp::vDbApp(HINSTANCE hInstance)
    : vApp(hInstance) {
}

void vDbApp::addDbConnection(const std::wstring& name, std::unique_ptr<dbConnection> conn) {
    if (!conn) {
        ConsoleManager::getInstance().log(L"[ERROR] vDbApp::addDbConnection: Încercare de a adăuga o conexiune NULL.");
        return;
    }

    if (!conn->isConnected()) {
        ConsoleManager::getInstance().log(L"[WARNING] vDbApp::addDbConnection: Se adaugă o conexiune neactivă cu numele '" + std::wstring(name.begin(), name.end()) + L"'.");
    }

    m_dbConnections[name] = std::move(conn);
    //ConsoleManager::getInstance().log(L"[LOG] vDbApp::addDbConnection: Conexiunea '" + std::wstring(name.begin(), name.end()) + L"' a fost adăugată.");
}

dbConnection* vDbApp::getDbConnection(const std::wstring& name) {
    auto it = m_dbConnections.find(name);
    if (it != m_dbConnections.end()) {
        return it->second.get();
    }
    ConsoleManager::getInstance().log(L"[WARNING] vDbApp::getDbConnection: Conexiunea '" + std::wstring(name.begin(), name.end()) + L"' nu a fost găsită.");
    return nullptr;
}

bool vDbApp::initGui() {
    
    return true;
}

void vDbApp::reconnectAll() {
    for (auto& pair : m_dbConnections) {
        const std::wstring& name = pair.first;
        dbConnection* conn = pair.second.get();
        ConsoleManager::getInstance().log(L"[INFO] vDbApp::reconnectAll: Incerc reconectare!");
        if (conn) {
            // Verificăm dacă conexiunea nu mai este activă
            if (!conn->isConnected()) {
                ConsoleManager::getInstance().log(L"[INFO] vDbApp::reconnectAll: Conexiunea '" + name + L"' este întreruptă. Încerc reconectarea...");

                // Încercăm să redeschidem baza de date
                if (conn->openDatabase()) {
                    ConsoleManager::getInstance().log(L"[SUCCESS] vDbApp::reconnectAll: S-a restabilit cu succes conexiunea la '" + name + L"'.");
                }
                else {
                    ConsoleManager::getInstance().log(L"[ERROR] vDbApp::reconnectAll: Tentativa de reconectare la '" + name + L"' a eșuat.");
                }
            }
        }
    }
}