#ifndef VENGINE_HPP
#define VENGINE_HPP

#pragma once


#include "vDatabase.hpp"
//#include "vDataLoader.hpp"
#include "vStorageManager.hpp"
#include "../sql/SqlQueryParser.hpp"
#include "../ui/ConsoleManager.hpp"

#include <filesystem>
#include <cwchar>
#include <cwctype>
#include <functional>

namespace fs = std::filesystem;


// Structură pentru a returna rezultatele într-un mod organizat
struct QueryResult {
    bool success = false;
    std::wstring errorMessage;

    // Structura tabelului rezultat (Metadata)
    std::vector<vColumn> columns;
    std::vector<std::wstring> aliases;

    // Datele propriu-zise
    //std::vector<std::vector<std::wstring>> data;
    std::vector<std::vector<vValue>> data;

    // Statistici utile
    size_t rowCount = 0;
    double executionTimeMs = 0.0;

    void clear() {
        success = false;
        errorMessage.clear();
        columns.clear();
        data.clear();
        rowCount = 0;
    }
};

class vEngine {
private:
    std::unique_ptr<vDatabase> m_db;
    bool m_isRunning;

public:
    vEngine() : m_isRunning(false) {
        m_db = std::make_unique<vDatabase>();
    }

    // 1. INIT: Încarcă datele (ex: din DBF)
    bool init() {
        LOG_INFO(L"vEngine: Se inițializează motorul de date...");
        // Aici poți crea schemele default sau încărca fișierele de configurare
        m_isRunning = true;
        m_db->addSchema(L"admin");
        auto usersTable = std::make_unique<vTable>(L"users");
        usersTable->addColumn(L"ID", vDataType::Integer);
        usersTable->addColumn(L"USERNAME", vDataType::Text);
        usersTable->addColumn(L"PASSWORD", vDataType::Text);
        usersTable->addRow({ 1 ,L"admin",L"admin"});

        m_db->addTableToSchema(L"admin", std::move(usersTable));
        return true;
    }
    
    /*
    QueryResult executeQuery(const std::wstring& sql) {
        QueryResult result;
        auto startTime = std::chrono::high_resolution_clock::now();

        // 1. Parsare
        SqlQueryParser parser;
        if (!parser.parse(sql)) {
            result.errorMessage = L"SQL Syntax Error near: " + sql.substr(0, 10);
            return result;
        }

        LOG_DEBUG(L"Query Parser a extras tabelul: '" + parser.getTableName() + L"'");

        // 2. Identificare Tabel
        vTable* table = m_db->resolveTable(parser.getTableName());
        if (!table) {
            result.errorMessage = L"Table not found: " + parser.getTableName();
            return result;
        }

        // 3. Selecție coloane (pentru SELECT *)
        std::vector<int> projectionIndices;
        bool selectAll = false;

        for (const auto& sqlCol : parser.getColumns()) {
            if (sqlCol.column == "*") {
                selectAll = true;
                break;
            }
            int idx = table->getColumnIndex(std::wstring(sqlCol.column.begin(), sqlCol.column.end()));
            if (idx != -1) {
                projectionIndices.push_back(idx);
                result.columns.push_back(table->getColumns()[idx]);
            }
        }

        if (selectAll) {
            result.columns = table->getColumns();
            result.data = table->getData();
        }
        else {
            // Proiecție: construim noul set de date doar cu coloanele cerute
            for (const auto& fullRow : table->getData()) {
                std::vector<std::wstring> projectedRow;
                for (int idx : projectionIndices) {
                    projectedRow.push_back(fullRow[idx]);
                }
                result.data.push_back(projectedRow);
            }
        }

        // 4. Filtrare (Logica de WHERE va veni aici)
      
        result.rowCount = result.data.size();
        result.success = true;

        auto endTime = std::chrono::high_resolution_clock::now();
        result.executionTimeMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

        return result;
    }
    */

    QueryResult executeQuery(const std::wstring& sql) {
        QueryResult result;
        auto startTime = std::chrono::high_resolution_clock::now();

        SqlQueryParser parser;
        if (!parser.parse(sql)) {
            result.errorMessage = parser.getLastError().hasError
                ? parser.getLastError().message
                : (L"SQL Syntax Error near: " + sql.substr(0, 10));
            return result;
        }

        const Query query = parser.getQuery();
        vTable* table = m_db->resolveTable(parser.getTableName());
        if (!table) {
            result.errorMessage = L"Table not found: " + parser.getTableName();
            return result;
        }

        auto trim = [](std::wstring value) {
            const size_t first = value.find_first_not_of(L" \t\r\n");
            if (first == std::wstring::npos) return std::wstring();
            const size_t last = value.find_last_not_of(L" \t\r\n");
            return value.substr(first, last - first + 1);
        };
        auto uppercase = [](std::wstring value) {
            std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch) {
                return static_cast<wchar_t>(std::towupper(ch));
            });
            return value;
        };
        auto findColumnIndex = [&](std::wstring name) {
            name = trim(name);
            if (name.size() >= 2 && name.front() == L'"' && name.back() == L'"') {
                name = name.substr(1, name.size() - 2);
            }

            int index = table->getColumnIndex(name);
            if (index >= 0) return index;

            const size_t dot = name.find_last_of(L'.');
            if (dot != std::wstring::npos) name = name.substr(dot + 1);
            const std::wstring sought = uppercase(name);
            const auto& columns = table->getColumns();
            for (size_t i = 0; i < columns.size(); ++i) {
                if (uppercase(columns[i].name) == sought) return static_cast<int>(i);
            }
            return -1;
        };
        auto parseLiteral = [&](std::wstring expression) -> vValue {
            expression = trim(expression);
            if (expression.size() >= 2 &&
                ((expression.front() == L'\'' && expression.back() == L'\'') ||
                 (expression.front() == L'"' && expression.back() == L'"'))) {
                const wchar_t quote = expression.front();
                std::wstring value;
                for (size_t i = 1; i + 1 < expression.size(); ++i) {
                    value.push_back(expression[i]);
                    if (expression[i] == quote && i + 1 < expression.size() - 1 && expression[i + 1] == quote) {
                        ++i;
                    }
                }
                return value;
            }

            const std::wstring upperValue = uppercase(expression);
            if (upperValue == L"NULL") return std::monostate{};
            if (upperValue == L"TRUE") return true;
            if (upperValue == L"FALSE") return false;

            wchar_t* end = nullptr;
            const long long integer = std::wcstoll(expression.c_str(), &end, 10);
            if (end != expression.c_str() && *end == L'\0') return integer;

            end = nullptr;
            const double number = std::wcstod(expression.c_str(), &end);
            if (end != expression.c_str() && *end == L'\0') return number;
            return expression;
        };
        auto resolveOperand = [&](const QueryColumn& operand, const std::vector<vValue>& row) -> vValue {
            const std::wstring expression = trim(operand.rawExpression);
            const std::wstring upperExpression = uppercase(expression);
            const bool quoted = expression.size() >= 2 &&
                ((expression.front() == L'\'' && expression.back() == L'\'') ||
                 (expression.front() == L'"' && expression.back() == L'"'));
            if (operand.type == ColumnType::LITERAL || quoted || upperExpression == L"NULL" ||
                upperExpression == L"TRUE" || upperExpression == L"FALSE") {
                return parseLiteral(expression);
            }

            const int index = findColumnIndex(expression);
            if (index < 0) throw std::runtime_error("Unknown WHERE column: " + std::string(expression.begin(), expression.end()));
            if (static_cast<size_t>(index) >= row.size()) return std::monostate{};
            return row[index];
        };
        auto getNumber = [](const vValue& value, long double& number) {
            if (const auto* integer = std::get_if<int>(&value)) number = *integer;
            else if (const auto* integer = std::get_if<long long>(&value)) number = *integer;
            else if (const auto* real = std::get_if<double>(&value)) number = *real;
            else return false;
            return true;
        };
        auto getText = [](const vValue& value) -> const std::wstring* {
            return std::get_if<std::wstring>(&value);
        };
        auto likeMatches = [](const std::wstring& value, const std::wstring& pattern) {
            std::vector<bool> previous(value.size() + 1, false);
            previous[0] = true;
            for (wchar_t token : pattern) {
                std::vector<bool> current(value.size() + 1, false);
                if (token == L'%') {
                    current[0] = previous[0];
                    for (size_t i = 1; i <= value.size(); ++i) {
                        current[i] = previous[i] || current[i - 1];
                    }
                }
                else {
                    for (size_t i = 1; i <= value.size(); ++i) {
                        current[i] = previous[i - 1] && (token == L'_' || token == value[i - 1]);
                    }
                }
                previous = std::move(current);
            }
            return previous[value.size()];
        };

        std::function<bool(const std::shared_ptr<WhereClause>&, const std::vector<vValue>&)> evaluateCondition;
        evaluateCondition = [&](const std::shared_ptr<WhereClause>& node, const std::vector<vValue>& row) {
            if (!node) return true;

            bool matches = false;
            if (node->isGroup) {
                if (node->groupConnector == L"AND") {
                    matches = true;
                    for (const auto& child : node->subClauses) {
                        if (!evaluateCondition(child, row)) {
                            matches = false;
                            break;
                        }
                    }
                }
                else if (node->groupConnector == L"OR") {
                    for (const auto& child : node->subClauses) {
                        if (evaluateCondition(child, row)) {
                            matches = true;
                            break;
                        }
                    }
                }
                else {
                    throw std::runtime_error("Unsupported WHERE logical operator");
                }
            }
            else if (node->isUnary) {
                const vValue value = resolveOperand(node->leftOperand, row);
                const bool isNull = std::holds_alternative<std::monostate>(value);
                const std::wstring op = uppercase(trim(node->oper));
                if (op == L"IS NULL") matches = isNull;
                else if (op == L"IS NOT NULL") matches = !isNull;
                else throw std::runtime_error("Unsupported WHERE unary operator");
            }
            else {
                const vValue left = resolveOperand(node->leftOperand, row);
                const vValue right = resolveOperand(node->rightOperand, row);
                const std::wstring op = uppercase(trim(node->oper));

                if (op == L"LIKE" || op == L"NOT LIKE") {
                    const auto* leftText = getText(left);
                    const auto* rightText = getText(right);
                    if (!leftText || !rightText) throw std::runtime_error("LIKE requires text operands");
                    matches = likeMatches(*leftText, *rightText);
                    if (op == L"NOT LIKE") matches = !matches;
                }
                else {
                    if (std::holds_alternative<std::monostate>(left) ||
                        std::holds_alternative<std::monostate>(right)) {
                        matches = false;
                    }
                    else {
                        long double leftNumber = 0;
                        long double rightNumber = 0;
                        const bool bothNumbers = getNumber(left, leftNumber) && getNumber(right, rightNumber);
                        const auto* leftText = getText(left);
                        const auto* rightText = getText(right);
                        int comparison = 0;
                        if (bothNumbers) comparison = leftNumber < rightNumber ? -1 : (leftNumber > rightNumber ? 1 : 0);
                        else if (leftText && rightText) comparison = *leftText < *rightText ? -1 : (*leftText > *rightText ? 1 : 0);
                        else if (const auto* leftBool = std::get_if<bool>(&left)) {
                            const auto* rightBool = std::get_if<bool>(&right);
                            if (!rightBool) throw std::runtime_error("Incompatible WHERE operand types");
                            comparison = *leftBool == *rightBool ? 0 : (*leftBool ? 1 : -1);
                        }
                        else {
                            comparison = left == right ? 0 : 1;
                        }

                        if (op == L"=") matches = comparison == 0;
                        else if (op == L"!=" || op == L"<>") matches = comparison != 0;
                        else if (op == L">") matches = comparison > 0;
                        else if (op == L"<") matches = comparison < 0;
                        else if (op == L">=") matches = comparison >= 0;
                        else if (op == L"<=") matches = comparison <= 0;
                        else throw std::runtime_error("Unsupported WHERE operator: " + std::string(op.begin(), op.end()));
                    }
                }
            }

            return node->isNegated ? !matches : matches;
        };

        std::vector<int> projectionIndices;
        bool selectAll = false;
        for (const auto& sqlCol : parser.getColumns()) {
            if (sqlCol.type == ColumnType::WILDCARD || sqlCol.rawExpression == L"*") {
                selectAll = true;
                break;
            }

            const int index = findColumnIndex(sqlCol.rawExpression);
            if (index < 0) {
                result.errorMessage = L"Unknown column name: " + sqlCol.rawExpression;
                return result;
            }
            projectionIndices.push_back(index);
            const auto& tableCol = table->getColumns()[index];
            result.columns.push_back(tableCol);
            result.aliases.push_back(sqlCol.alias.empty() ? tableCol.name : sqlCol.alias);
        }

        if (selectAll) {
            result.columns = table->getColumns();
            result.aliases.clear();
            result.aliases.reserve(result.columns.size());
            for (const auto& col : result.columns) result.aliases.push_back(col.name);
        }

        const auto& rows = table->getData();
        result.data.reserve(rows.size());
        for (const auto& fullRow : rows) {
            if (!evaluateCondition(query.whereRoot, fullRow)) continue;

            if (selectAll) {
                result.data.push_back(fullRow);
            }
            else {
                std::vector<vValue> projectedRow;
                projectedRow.reserve(projectionIndices.size());
                for (int index : projectionIndices) projectedRow.push_back(fullRow[index]);
                result.data.push_back(std::move(projectedRow));
            }
        }

        result.rowCount = result.data.size();
        result.success = true;

        auto endTime = std::chrono::high_resolution_clock::now();
        result.executionTimeMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();
        return result;
    }

    // 3. SHUTDOWN: Eliberare resurse
    void shutdown() {
        LOG_INFO(L"vEngine: Oprire sistem...");
        m_isRunning = false;
        // Curățenie dacă e cazul
    }

    vDatabase* getDB() { return m_db.get(); }

    QueryResult getSchemaCatalog() {
        QueryResult result;
        auto startTime = std::chrono::high_resolution_clock::now();

        result.columns = { {L"Schema"}, {L"Table Name"}, {L"Rows"} };
        for (size_t i = 0; i < result.columns.size(); ++i) {
            result.aliases.push_back(result.columns[i].name);
        }

        const auto& schemas = m_db->getSchemas();

        for (auto const& [schemaName, schemaPtr] : schemas) {
            const auto& tables = schemaPtr->getTables();

            for (auto const& [tableName, tablePtr] : tables) {
                // MODIFICARE: Folosim vValue în loc de wstring pentru rând
                std::vector<vValue> row;

                // Conversia de la wstring la vValue se face implicit aici
                row.push_back(vValue(schemaName));
                row.push_back(vValue(tableName));

                // Pentru numărul de rânduri, e mai bine să îl stocăm ca număr, nu string
                row.push_back(vValue(static_cast<long long>(tablePtr->getData().size())));

                result.data.push_back(row); // Acum argumentele se potrivesc
            }
        }

        result.success = true;
        result.rowCount = (int)result.data.size();

        auto endTime = std::chrono::high_resolution_clock::now();
        result.executionTimeMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

        return result;
    }

    QueryResult describeTable(const std::wstring& tableName) {
        QueryResult result;
        vTable* table = m_db->resolveTable(tableName);

        if (!table) {
            result.success = false;
            result.errorMessage = L"Table not found: " + tableName;
            return result;
        }

        result.columns = {
            {L"Index", vDataType::Integer},
            {L"Column Name", vDataType::Text},
            {L"Type", vDataType::Text},
            {L"Length", vDataType::Text},      // Am schimbat în Text pentru a afișa "MAX"
            {L"Precision", vDataType::Integer},
            {L"Nullable", vDataType::Text}     // "YES" sau "NO"
        };

        for (size_t i = 0; i < result.columns.size(); ++i) {
            result.aliases.push_back(result.columns[i].name);
        }

        const auto& tableCols = table->getColumns();
        for (size_t i = 0; i < tableCols.size(); ++i) {
            std::vector<vValue> row;

            row.push_back((int)i);
            row.push_back(tableCols[i].name);

            // Mapare Tip
            std::wstring cType;
            switch (tableCols[i].type) {
            case vDataType::Date:    cType = L"DATE"; break;
            case vDataType::Double:  cType = L"DOUBLE"; break;
            case vDataType::Integer: cType = L"INTEGER"; break;
            case vDataType::Text:    cType = L"TEXT"; break;
            case vDataType::Boolean: cType = L"BOOLEAN"; break;
            case vDataType::Vector:  cType = L"VECTOR"; break;
            case vDataType::Json:    cType = L"JSON"; break;
            default:                 cType = L"UNKNOWN"; break;
            }
            row.push_back(cType);

            // LOGICA PENTRU LUNGIME (0 -> MAX)
            if (tableCols[i].nativeLength <= 0) {
                row.push_back(L"MAX");
            }
            else {
                row.push_back(std::to_wstring(tableCols[i].nativeLength));
            }

            row.push_back(tableCols[i].nativePrecision);

            // LOGICA PENTRU NULLABLE
            row.push_back(tableCols[i].isNullable ? L"YES" : L"NO");

            result.data.push_back(row);
        }

        result.success = true;
        result.rowCount = (int)result.data.size();
        return result;
    }

    bool saveState(const std::wstring& filePath) {
        try {
            LOG_INFO(L"Initiating binary serialization to: " + filePath);
            // Transmitem baza de date (m_db) managerului de stocare
            if (vStorageManager::saveDatabase(m_db.get(), filePath)) {
                return true;
            }
        }
        catch (const std::exception& e) {
            std::string err(e.what());
            LOG_ERROR(L"Serialization exception: " + std::wstring(err.begin(), err.end()));
        }
        return false;
    }

    bool loadState(const std::wstring& filePath) {
        LOG_INFO(L"Restoring database state...");

        // 1. Cream o instanta noua (asta sterge tot ce era inainte in m_db)
        auto newDb = std::make_unique<vDatabase>();

        // 2. Incarcam datele din fisier in aceasta instanta noua
        // Daca incarcarea esueaza, nu am pierdut baza de date veche inca
        if (vStorageManager::loadDatabase(newDb.get(), filePath)) {

            // 3. Succes! Inlocuim baza de date veche cu cea incarcata
            m_db = std::move(newDb);

            LOG_SUCCESS(L"Database state restored from " + filePath);
            return true;
        }

        LOG_ERROR(L"Failed to restore database state. Keeping current session data.");
        return false;
    }

    void inspectState(const std::wstring& filePath) {
        // Verificăm dacă fișierul există înainte de a începe
        if (!std::filesystem::exists(filePath)) {
            LOG_ERROR(L"File not found: " + filePath);
            return;
        }

        // Delegăm către managerul de stocare
        vStorageManager::inspectDatabase(filePath);
    }
    /*
    bool importData(const std::wstring& type, const std::wstring& path, const std::wstring& target) {
        // Tot ce face Engine-ul este să instanțieze Loader-ul și să îi dea comanda
        vDataLoader loader(this);
        return loader.importExternalData(type, path, target);
    }
    */
};

#endif