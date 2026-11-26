#ifndef XLSX_TEMPLATE_HPP
#define XLSX_TEMPLATE_HPP

#include <string>
#include <map>
#include <filesystem>
#include <OpenXLSX.hpp>

class xlsxTemplate {
private:
    std::wstring m_templatePath;
    std::map<std::wstring, std::wstring> m_variables; // Exemplu: {"{DATA_START}" -> "2026-08-01", "{TITLE}" -> "Centralizator"}
    OpenXLSX::XLDocument m_doc;
    bool m_isLoaded = false;

public:
    explicit xlsxTemplate(const std::wstring& templatePath);
    ~xlsxTemplate();

    // Setează o variabilă care va fi înlocuită în șablon (ex: setVar(L"DATA_START", L"2026-08-01"))
    void setVar(const std::wstring& key, const std::wstring& value);

    // Încarcă și copiază șablonul la destinație
    bool open(const std::wstring& outputPath);

    // Înlocuiește toate tag-urile {CHEIE} găsite în celulele foii de lucru
    bool replaceVariables(const std::string& sheetName = "Sheet1");

    // Găsește un marker (ex: {DATA_START}), îi află poziția, îl șterge și returnează rândul și coloana
    bool findMarkerPosition(const std::string& marker, uint32_t& outRow, uint16_t& outCol, const std::string& sheetName = "Sheet1");

    // Salvează și închide documentul
    void save();
    void close();

    // Acces direct la documentul OpenXLSX dacă ai nevoie de operațiuni avansate
    OpenXLSX::XLDocument& getDoc() { return m_doc; }
};

#endif // XLSX_TEMPLATE_HPP