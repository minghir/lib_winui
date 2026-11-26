#ifndef CONFIGLOADER_HPP
#define CONFIGLOADER_HPP

#include <map>
#include <set>
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <windows.h>
#include <wincrypt.h>
#include "stringUtils.hpp"
#include "CryptoUtils.hpp"

class ConfigLoader {
private:
    std::map<std::wstring, std::wstring> m_settings;
    std::set<std::wstring> m_sensitiveKeys; // Set dinamic configurabil din exterior
    std::string m_loadedFilePath;

public:
    ConfigLoader() = default;

    // --- METODE PENTRU GESTIONAREA CHEILOR SENSIBILE ---

    // Adaugă o cheie individuală ca fiind sensibilă
    void registerSensitiveKey(const std::wstring& key) {
        m_sensitiveKeys.insert(key);
    }

    // Adaugă o listă de chei sensibile specifice aplicației curente
    void registerSensitiveKeys(const std::vector<std::wstring>& keys) {
        for (const auto& k : keys) {
            m_sensitiveKeys.insert(k);
        }
    }

    // Verifică dacă o cheie este marcată ca fiind sensibilă
    bool isSensitiveKey(const std::wstring& key) const {
        return m_sensitiveKeys.count(key) > 0;
    }

    // --- ÎNCĂRCARE ȘI SALVARE ---

    // Încărcare din fișier (cu decriptare automată a valorilor ENC:)
    bool load(const std::string& filepath) {
        m_loadedFilePath = filepath;
        std::ifstream fin(filepath);
        if (!fin.is_open()) return false;

        m_settings.clear();
        std::string line;

        while (std::getline(fin, line)) {
            // Eliminăm comentariile inline
            size_t hashPos = line.find('#');
            if (hashPos != std::string::npos)
                line = line.substr(0, hashPos);

            line = trim(line);
            if (line.empty()) continue;

            size_t sep = line.find('=');
            if (sep != std::string::npos) {
                std::string key = trim(line.substr(0, sep));
                std::string val = trim(line.substr(sep + 1));

                if (!val.empty() && val.front() == '\"') val.erase(0, 1);
                if (!val.empty() && val.back() == '\"') val.pop_back();

                if (!key.empty()) {
                    std::wstring wKey = str_to_wstr(key);
                    std::wstring wVal = str_to_wstr(val);

                    // AUTO-DETECTARE: Dacă valoarea din fișier era deja criptată, 
                    // reținem automat cheia ca fiind sensibilă!
                    if (wVal.rfind(L"ENC:", 0) == 0) {
                        m_sensitiveKeys.insert(wKey);
                    }

                    // Decriptăm valoarea pentru a o folosi în memorie
                    m_settings[wKey] = CryptoUtils::DecryptString(wVal);
                }
            }
        }
        return true;
    }

    // Salvare în fișier (criptează automat valorile sensibile)
    bool save(const std::string& filepath = "") {
        std::string targetPath = filepath.empty() ? m_loadedFilePath : filepath;
        if (targetPath.empty()) return false;

        std::ofstream fout(targetPath);
        if (!fout.is_open()) return false;

        for (const auto& pair : m_settings) {
            std::wstring key = pair.first;
            std::wstring val = pair.second;

            // Dacă cheia a fost înregistrată ca fiind sensibilă, o criptăm la salvare
            if (isSensitiveKey(key) && !val.empty()) {
                val = CryptoUtils::EncryptString(val);
            }

            fout << wstr_to_str(key) << " = " << wstr_to_str(val) << "\n";
        }

        return true;
    }

    // --- ACCESORI ---

    std::wstring get(const std::wstring& key, const std::wstring& defaultValue = L"") const {
        auto it = m_settings.find(key);
        return (it != m_settings.end()) ? it->second : defaultValue;
    }

    std::wstring get(const std::string& key, const std::wstring& defaultValue = L"") const {
        return get(str_to_wstr(key), defaultValue);
    }

    // Setează o valoare cu opțiunea de a o marca direct ca sensibilă
    void set(const std::wstring& key, const std::wstring& value, bool isSensitive = false) {
        m_settings[key] = value;
        if (isSensitive) {
            m_sensitiveKeys.insert(key);
        }
    }

    void set(const std::string& key, const std::wstring& value, bool isSensitive = false) {
        set(str_to_wstr(key), value, isSensitive);
    }

    const std::map<std::wstring, std::wstring>& getAllSettings() const {
        return m_settings;
    }
};

#endif // CONFIGLOADER_HPP