#ifndef VTABLE_HPP
#define VTABLE_HPP

#pragma once

#include <variant>
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <algorithm>
#include <stdexcept>

// Wrapper ușor pentru JSON (păstrează JSON-ul validat/serializat UTF-16 sau UTF-8, distinct în std::variant)
struct vJson {
    std::wstring raw;
    bool operator==(const vJson& other) const { return raw == other.raw; }
};

using vValue = std::variant<std::monostate, 
                            std::wstring, 
                            int, 
                            double, 
                            long long, 
                            bool, 
                            std::vector<float>, // <-- Vector (ex. 768 float-uri pentru nomic-embed-text) 
                            vJson               // <-- Json distinct de Text
                            >;

// Tipuri de date suportate de motorul tău SQL
enum class vDataType {
    Text,
    Integer,
    Double,
    Date,
    Boolean,
    Vector,             
    Json                
};

struct VectorSearchHit {
    size_t rowIndex;
    double similarity;
};

inline double cosineSimilarity(const std::vector<float>& a, const std::vector<float>& b) {
    if (a.size() != b.size() || a.empty()) return 0.0;
    double dot = 0.0, normA = 0.0, normB = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        dot += static_cast<double>(a[i]) * b[i];
        normA += static_cast<double>(a[i]) * a[i];
        normB += static_cast<double>(b[i]) * b[i];
    }
    double denom = std::sqrt(normA) * std::sqrt(normB);
    return denom > 0.0 ? (dot / denom) : 0.0;
}

// Definiția unei coloane (Nume + Tip)
struct vColumn {
    std::wstring name;
    vDataType type;
    int nativeLength = 0;   // Dimensiunea din sursa originală (ex: DBF fieldLength)
    int nativePrecision = 0; // Pentru numere (zecimale)
    bool isNullable = true; // Implicit, coloanele permit NULL
    std::wstring description;

};



class vTable {
private:
    std::wstring m_name;
    std::vector<vColumn> m_columns;
    // Mapăm numele coloanei la indexul ei (0, 1, 2...) pentru viteză
    std::map<std::wstring, size_t> m_columnIndex;

    // Stocarea datelor: un vector de rânduri, fiecare rând fiind un vector de string-uri
    //std::vector<std::vector<std::wstring>> m_rows;
    std::vector<std::vector<vValue>> m_rows;
public:
    vTable(const std::wstring& name) : m_name(name) {}

    ~vTable() = default;

    const std::wstring& getName() const { return m_name; }

    // Configurarea structurii tabelului
    // Opțiunea A: Adăugare prin parametri (simplu de apelat)
    void addColumn(const std::wstring& name, vDataType type, int length = 0, int precision = 0) {
        m_columnIndex[name] = m_columns.size();
        m_columns.push_back({ name, type, length, precision, true, L"" });
    }

    // Opțiunea B: Adăugare prin structură (curat pentru obiecte complexe)
    void addColumn(const vColumn& col) {
        m_columnIndex[col.name] = m_columns.size();
        m_columns.push_back(col);
    }

    // Inserarea datelor
    /*
    void addRow(const std::vector<std::wstring>& rowData) {
        // Opțional: poți valida aici dacă rowData.size() == m_columns.size()
        m_rows.push_back(rowData);
    }
    */
    void addRow(const std::vector<vValue>& rowData) {
        if (rowData.size() != m_columns.size()) {
            throw std::invalid_argument("Row column count mismatch!");
        }

        for (size_t i = 0; i < m_columns.size(); ++i) {
            if (m_columns[i].type == vDataType::Vector && m_columns[i].nativeLength > 0) {
                if (const auto* vec = std::get_if<std::vector<float>>(&rowData[i])) {
                    if (static_cast<int>(vec->size()) != m_columns[i].nativeLength) {
                        throw std::invalid_argument("Vector dimension mismatch!");
                    }
                }
            }
        }

        m_rows.push_back(rowData);
    }

    // Acces pentru Motorul de Query (Executor)
    const std::vector<vColumn>& getColumns() const { return m_columns; }
    //const std::vector<std::vector<std::wstring>>& getData() const { return m_rows; }
    const std::vector<std::vector<vValue>>& getData() const { return m_rows; }

    int getColumnIndex(const std::wstring& colName) const {
        auto it = m_columnIndex.find(colName);
        if (it != m_columnIndex.end()) {
            return (int)it->second;
        }
        return -1; // Coloana nu există
    }

    size_t getRowCount() const { return m_rows.size(); }

    std::vector<VectorSearchHit> searchSimilar(
        const std::wstring& vectorColName,
        const std::vector<float>& queryVec,
        size_t topK,
        double minSimilarity = 0.0,
        int filterColIdx = -1,
        const vValue& filterVal = std::monostate{}
    ) const {
        int vecColIdx = getColumnIndex(vectorColName);
        if (vecColIdx < 0) return {};

        std::vector<VectorSearchHit> hits;
        hits.reserve(m_rows.size());

        for (size_t r = 0; r < m_rows.size(); ++r) {
            const auto& row = m_rows[r];
            if (filterColIdx >= 0 && row[filterColIdx] != filterVal) {
                continue; // ex. filtrare după project_id == $2
            }
            if (const auto* vec = std::get_if<std::vector<float>>(&row[vecColIdx])) {
                double sim = cosineSimilarity(*vec, queryVec);
                if (sim >= minSimilarity) {
                    hits.push_back({ r, sim });
                }
            }
        }

        size_t k = std::min<size_t>(topK, hits.size());
        std::partial_sort(hits.begin(), hits.begin() + k, hits.end(),
            [](const VectorSearchHit& a, const VectorSearchHit& b) {
                return a.similarity > b.similarity;
            });
        hits.resize(k);
        return hits;
    }

    size_t deleteRowsWhere(int colIdx, const vValue& matchVal) {
        if (colIdx < 0 || colIdx >= static_cast<int>(m_columns.size())) return 0;
        size_t before = m_rows.size();
        m_rows.erase(
            std::remove_if(m_rows.begin(), m_rows.end(), [&](const std::vector<vValue>& row) {
                return row[colIdx] == matchVal;
                }),
            m_rows.end()
                    );
        return before - m_rows.size();
    }
};

#endif