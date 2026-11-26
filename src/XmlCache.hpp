#include <map>
#include <string>
#include <vector>
#include <memory>
#include "pugixml.hpp"
#include "stringUtils.hpp"
#include "ui/ConsoleManager.hpp"
#include "ui/vApp.hpp"

class XmlCache {
private:
    // Stocăm documentele într-un map: calea_fisierului -> obiect_document
    std::map<std::string, std::shared_ptr<pugi::xml_document>> m_cache;

public:
    static XmlCache& getInstance() {
        static XmlCache instance;
        return instance;
    }
    
    /*
    std::shared_ptr<pugi::xml_document> getXml(const std::string& path, bool forceReload = false) {
        if (forceReload) {
            m_cache.erase(path); // Forțăm eliminarea versiunii vechi
        }

        auto it = m_cache.find(path);
        if (it != m_cache.end()) {
            LOG_SUCCESS(L"Am incarcat din cache: " + str_to_wstr(path));
            return it->second;
        }
        else {
            LOG_WARNING(L"Am incarcat din fisier: " + str_to_wstr(path));
        }

        auto doc = std::make_shared<pugi::xml_document>();
        // Folosim pugi::parse_default pentru viteză sau poți adăuga pugi::parse_comments dacă ai nevoie
        pugi::xml_parse_result result = doc->load_file(path.c_str());

        if (!result) {
            LOG_ERROR(L"Eroare la încărcare XML: " + str_to_wstr(path));
            return nullptr;
        }

        m_cache[path] = doc;
        return doc;
    }
    */

    std::shared_ptr<pugi::xml_document> getXml(const std::string& path, bool forceReload = false) {
        if (forceReload) {
            m_cache.erase(path); // Forțăm eliminarea versiunii vechi
        }

        auto it = m_cache.find(path);
        if (it != m_cache.end()) {
            // LOG_SUCCESS(L"Am incarcat din cache: " + str_to_wstr(path));
            return it->second;
        }

        auto doc = std::make_shared<pugi::xml_document>();

        // --- NOU: Obținem mereu calea absolută ---
        // Ne asigurăm că dacă CWD s-a modificat (din cauza SaveFileDialog), găsim mereu XML-ul corect!
        std::wstring absolutePathW = vApp::getAppInstance()->getAppSubPath(str_to_wstr(path));
        std::string absolutePath = wstr_to_str(absolutePathW);

        pugi::xml_parse_result result = doc->load_file(absolutePath.c_str());

        if (!result) {
            LOG_ERROR(L"Eroare la încărcare XML: " + str_to_wstr(absolutePath));
            return nullptr;
        }

        m_cache[path] = doc;
        return doc;
    }

    // Opțional: Metodă să le pre-încarci pe toate la startul aplicației
    void preload(const std::vector<std::string>& paths) {
        for (const auto& path : paths) {
            getXml(path);
        }
    }
};