#ifndef VDBGRID_HPP
#define VDBGRID_HPP

#pragma once

#include "vGrid.hpp"
#include "..\dbConnection.hpp"
#include <string>
#include <map>

// Adaugă o dependență pentru a folosi imaginile în antetul coloanei
#include <commctrl.h>

class vDbGrid : public vGrid {
public:
    // Constructor
    explicit vDbGrid(
        HINSTANCE hInstance,
        const std::string& id,
        int x, int y, int width, int height,
        EventDispatcher& dispatcher,
        dbConnection* db
    );

    // Destructor
    virtual ~vDbGrid() = default;

    
    virtual bool populate(const std::wstring& query);
    bool populate(const std::wstring& query, const std::vector<std::wstring>& params);

    void clear();
   
    const std::vector<std::wstring>& getColumnNames() const;
    const std::map<std::wstring, int>& getColumnWidths() const;
    unsigned long int getRowsCount() const;

    void setColumnLabels(const std::map<std::wstring, std::wstring>& labels);
    void setColumnLabel(const std::wstring& dbColumnName, const std::wstring& label);
    void setColumnWidth(const std::wstring& dbColumnName, int width);
   // void setUniqueIdField(std::string str) { m_uniqueIdField = str; }
   // std::string getUniqueIdField() { return m_uniqueIdField; }

    std::wstring getQuery() { return m_query; }

    std::wstring getDbColumnName(int columnIndex) const;

    int getColumnWidthByIndex(int columnIndex) const;

    std::wstring getCellValueByFieldName(int rowIndex, const std::string& fieldName);

    std::wstring getColumnName(int index) const {
        if (index >= 0 && index < (int)m_columnNames.size()) {
            return m_columnNames[index];
        }
        return L"Coloana " + std::to_wstring(index);
    }

    int getColumnCount() const {
        return (int)m_columnNames.size();
    }

    std::wstring getColumnFieldName(int index) const {
        if (index >= 0 && index < (int)m_columnNames.size()) {
            return m_columnNames[index];
        }
        return L"";
    }

    std::wstring getCellValue(int rowIndex, int colIndex) const {
        // Aici apelezi metoda ta existentă de preluare a textului din grid (vGrid)
        // Probabil se numește getItemText sau similar în clasa de bază vGrid
        return this->getCellText(rowIndex, colIndex);
    }

    void setTargetQuery(std::wstring query) { 
           m_query = query; 
           setAttribute(L"targetQuery", m_query); 
    }

    void setDbConnection(dbConnection* db) {
        this->m_db = db;
        if (!m_db || !m_db->isConnected()) {
            ConsoleManager::getInstance().log(L"[ERROR] vDbGrid::setDbConnection: Conexiunea la baza de date este invalidă.");
            // Poți lansa o excepție aici sau poți gestiona eroarea mai târziu.
        }
        else {
            ConsoleManager::getInstance().log(L"[INFO] vDbGrid::setDbConnection: Conexiunea la baza de date este validă.");
        }
    }

    // 1. Setează care e coloana unică (ex: "luna_an")
    void setUniqueIdField(const std::string& str) { m_uniqueIdField = str; }
    std::string getUniqueIdField() const { return m_uniqueIdField; }

    // 2. Funcția magică care extrage ID-ul rândului selectat
    std::wstring getSelectedId() const {
        // Caută indexul rândului selectat din gridul de bază
        int rowIndex = getSelectedRow();
        if (rowIndex < 0) return L""; // Nimic selectat

        // Caută care e indexul coloanei cu numele setat ca "Unique ID"
        int colIndex = getColumnIndexByDbName(m_uniqueIdField);
        if (colIndex < 0) return L""; // Coloana unică nu a fost găsită

        // Returnează valoarea celulei de la rândul și coloana găsită
        return getCellValue(rowIndex, colIndex);
    }

    void hideColumnByDbName(const std::string& fieldName) {
        int colIndex = getColumnIndexByDbName(fieldName);
        if (colIndex >= 0) {
            // Apelăm metoda de ascundere din vGrid
            hideColumn(colIndex);
        }
    }

    void unhideColumnByDbName(const std::string& fieldName) {
        int colIndex = getColumnIndexByDbName(fieldName);
        if (colIndex >= 0) {
            unhideColumn(colIndex);
        }
    }

protected:
    dbConnection* m_db;

    std::wstring m_query;
    std::string m_uniqueIdField;
    std::vector<std::wstring> m_params;
    
    std::vector<std::wstring> m_columnNames;
    std::map<std::wstring, std::wstring> m_columnLabels; // Rămâne membru privat
    std::map<std::wstring, int> m_columnWidths; // Numele coloanei -> Lățimea
    unsigned long int m_rowsCount = 0;

    int getColumnIndexByDbName(const std::string& fieldName) const;
    void refreshHeaderLabels();
};

#endif // VDBGRID_HPP


