#include "xlsxTemplate.hpp"
#include "../ui/vApp.hpp"
#include "../ui/ConsoleManager.hpp"
#include "../stringUtils.hpp"
#include <algorithm>

xlsxTemplate::xlsxTemplate(const std::wstring& templatePath) {
    // Rezolvăm calea absolută folosind sistemul tău din vApp
    std::wstring absolutePath = vApp::getAppInstance()->getAppSubPath(templatePath);
    m_templatePath = absolutePath;
}

xlsxTemplate::~xlsxTemplate() {
    close();
}

void xlsxTemplate::setVar(const std::wstring& key, const std::wstring& value) {
    // Asigurăm formatul cu acolade dacă utilizatorul a uitat să le pună
    std::wstring formattedKey = key;
    if (formattedKey.front() != L'{') formattedKey = L"{" + formattedKey;
    if (formattedKey.back() != L'}') formattedKey = formattedKey + L"}";

    m_variables[formattedKey] = value;
}

bool xlsxTemplate::open(const std::wstring& outputPath) {
    try {
        if (!std::filesystem::exists(m_templatePath)) {
            LOG_ERROR(L"[xlsxTemplate] Template-ul nu există: " + m_templatePath);
            return false;
        }

        // Copiem template-ul la destinația finală aleasă de utilizator
        std::filesystem::copy_file(
            m_templatePath,
            std::filesystem::path(outputPath),
            std::filesystem::copy_options::overwrite_existing
        );

        // Deschidem copia
        m_doc.open(wstring_to_utf8(outputPath));
        m_isLoaded = true;
        return true;
    }
    catch (const std::exception& e) {
        LOG_ERROR(L"[xlsxTemplate] Eroare la deschidere: " + str_to_wstr(e.what()));
        return false;
    }
}

bool xlsxTemplate::replaceVariables(const std::string& sheetName) {
    if (!m_isLoaded) return false;

    try {
        auto wks = m_doc.workbook().worksheet(sheetName);

        // Parcurgem celulele foii de lucru (rând cu rând, coloană cu coloană)
        // Pentru eficiență, parcurgem rândurile active
        uint32_t rowCount = wks.rowCount();
        uint16_t colCount = wks.columnCount();

        for (uint32_t r = 1; r <= rowCount; ++r) {
            for (uint16_t c = 1; c <= colCount; ++c) {
                auto cell = wks.cell(r, c);

                if (cell.value().type() == OpenXLSX::XLValueType::String) {
                    std::string cellValStr = cell.value().get<std::string>();
                    std::wstring cellVal = utf8_to_wstring(cellValStr);

                    // Verificăm dacă celula conține vreuna din variabilele noastre
                    bool modified = false;
                    for ( const auto& [key, val] : m_variables) {
                    size_t pos = cellVal.find(key);
                    if (pos != std::wstring::npos) {
                        // Înlocuim tag-ul cu valoarea
                        cellVal.replace(pos, key.length(), val);
                        modified = true;
                    }
                    }

                    if (modified) {
                        cell.value() = wstring_to_utf8(cellVal);
                    }
                }
            }
        }
        return true;
    }
    catch (const std::exception& e) {
        LOG_ERROR(L"[xlsxTemplate] Eroare la înlocuirea variabilelor: " + str_to_wstr(e.what()));
        return false;
    }
}

bool xlsxTemplate::findMarkerPosition(const std::string& marker, uint32_t& outRow, uint16_t& outCol, const std::string& sheetName) {
    if (!m_isLoaded) return false;

    try {
        auto wks = m_doc.workbook().worksheet(sheetName);
        uint32_t rowCount = wks.rowCount();
        uint16_t colCount = wks.columnCount();

        std::string upperMarker = marker;
        std::transform(upperMarker.begin(), upperMarker.end(), upperMarker.begin(), ::toupper);

        for (uint32_t r = 1; r <= rowCount; ++r) {
            for (uint16_t c = 1; c <= colCount; ++c) {
                auto cell = wks.cell(r, c);
                if (cell.value().type() == OpenXLSX::XLValueType::String) {
                    std::string val = cell.value().get<std::string>();
                    std::transform(val.begin(), val.end(), val.begin(), ::toupper);

                    if (val.find(upperMarker) != std::string::npos) {
                        outRow = r;
                        outCol = c;
                        cell.value() = ""; // Curățăm marker-ul
                        return true;
                    }
                }
            }
        }
    }
    catch (...) {}

    return false;
}

void xlsxTemplate::save() {
    if (m_isLoaded) {
        m_doc.save();
    }
}

void xlsxTemplate::close() {
    if (m_isLoaded) {
        m_doc.close();
        m_isLoaded = false;
    }
}