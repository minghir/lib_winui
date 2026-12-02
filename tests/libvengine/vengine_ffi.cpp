// vengine_ffi.cpp
#include "vengine_ffi.h"
#include"../../src/vdb_engine/vEngine.hpp"

#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <mutex>
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
static std::wstring utf8_to_wide(const char* str) {
    if (!str || !*str) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str, -1, nullptr, 0);
    if (len <= 1) return L"";
    std::wstring out(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str, -1, out.data(), len);
    return out;
}

static std::string wide_to_utf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), out.data(), len, nullptr, nullptr);
    return out;
}
#endif

static char* dup_cstr(const std::string& s) {
    char* buf = static_cast<char*>(std::malloc(s.size() + 1));
    if (buf) {
        std::memcpy(buf, s.c_str(), s.size() + 1);
    }
    return buf;
}

static std::string escape_json(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (unsigned char c : s) {
        switch (c) {
        case '"':  out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n";  break;
        case '\r': out += "\\r";  break;
        case '\t': out += "\\t";  break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                out += buf;
            }
            else {
                out.push_back(static_cast<char>(c));
            }
        }
    }
    return out;
}

struct vEngineHandle {
    vEngine engine;
    std::mutex mtx;
};

extern "C" {

    vEngineHandle* vengine_create(void) {
        return new (std::nothrow) vEngineHandle();
    }

    void vengine_destroy(vEngineHandle* handle) {
        delete handle;
    }
    /*
    int32_t vengine_init_cortex(vEngineHandle* handle) {
        if (!handle) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        auto* db = handle->engine.getDB();
        db->addSchema(L"brain");

        if (!db->resolveTable(L"brain.projects")) {
            auto projects = std::make_unique<vTable>(L"projects");
            projects->addColumn(L"id", vDataType::Integer);
            projects->addColumn(L"name", vDataType::Text);
            projects->addColumn(L"project_type", vDataType::Text);
            projects->addColumn(L"root_path", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(projects));
        }

        if (!db->resolveTable(L"brain.source_files")) {
            auto files = std::make_unique<vTable>(L"source_files");
            files->addColumn(L"project_id", vDataType::Integer);
            files->addColumn(L"path", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(files));
        }

        if (!db->resolveTable(L"brain.memories")) {
            auto memories = std::make_unique<vTable>(L"memories");
            memories->addColumn(L"project_id", vDataType::Integer);
            memories->addColumn(L"content", vDataType::Text);
            memories->addColumn(L"content_type", vDataType::Text);
            memories->addColumn(L"embedding_768", vDataType::Vector, 768);
            memories->addColumn(L"meta", vDataType::Json);
            db->addTableToSchema(L"brain", std::move(memories));
        }

        if (!db->resolveTable(L"brain.chat_history")) {
            auto history = std::make_unique<vTable>(L"chat_history");
            history->addColumn(L"project_id", vDataType::Integer);
            history->addColumn(L"role", vDataType::Text);
            history->addColumn(L"content", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(history));
        }

        return 1;
    }
    */
    int32_t vengine_save_state(vEngineHandle* handle, const char* path_utf8) {
        if (!handle || !path_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);
        return handle->engine.saveState(utf8_to_wide(path_utf8)) ? 1 : 0;
    }

    int32_t vengine_load_state(vEngineHandle* handle, const char* path_utf8) {
        if (!handle || !path_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);
        return handle->engine.loadState(utf8_to_wide(path_utf8)) ? 1 : 0;
    }
    /*
    int64_t vengine_add_project(vEngineHandle* handle, const char* name, const char* project_type, const char* root_path) {
        if (!handle || !name || !project_type) return -1;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.projects");
        if (!tbl) return -1;

        long long max_id = 0;
        for (const auto& row : tbl->getData()) {
            if (const auto* id = std::get_if<long long>(&row[0])) {
                if (*id > max_id) max_id = *id;
            }
        }
        long long new_id = max_id + 1;

        vValue root_val = (root_path && *root_path) ? vValue(utf8_to_wide(root_path)) : vValue(std::monostate{});
        tbl->addRow({
            new_id,
            utf8_to_wide(name),
            utf8_to_wide(project_type),
            root_val
            });
        return new_id;
    }
    */
    int32_t vengine_delete_project(vEngineHandle* handle, int64_t project_id) {
        if (!handle) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);
        auto* db = handle->engine.getDB();

        if (auto* tbl = db->resolveTable(L"brain.memories")) {
            tbl->deleteRowsWhere(tbl->getColumnIndex(L"project_id"), static_cast<long long>(project_id));
        }
        if (auto* tbl = db->resolveTable(L"brain.source_files")) {
            tbl->deleteRowsWhere(tbl->getColumnIndex(L"project_id"), static_cast<long long>(project_id));
        }
        if (auto* tbl = db->resolveTable(L"brain.chat_history")) {
            tbl->deleteRowsWhere(tbl->getColumnIndex(L"project_id"), static_cast<long long>(project_id));
        }
        if (auto* tbl = db->resolveTable(L"brain.projects")) {
            return tbl->deleteRowsWhere(tbl->getColumnIndex(L"id"), static_cast<long long>(project_id)) > 0 ? 1 : 0;
        }
        return 0;
    }
    /*
    char* vengine_list_projects(vEngineHandle* handle) {
        if (!handle) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.projects");
        if (!tbl) return dup_cstr("[]");

        std::string json = "[";
        const auto& rows = tbl->getData();
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i > 0) json += ",";
            long long id = std::get<long long>(rows[i][0]);
            std::string name = wide_to_utf8(std::get<std::wstring>(rows[i][1]));
            std::string ptype = wide_to_utf8(std::get<std::wstring>(rows[i][2]));
            std::string root = "";
            if (const auto* r = std::get_if<std::wstring>(&rows[i][3])) {
                root = wide_to_utf8(*r);
            }

            json += "{\"id\":" + std::to_string(id)
                + ",\"name\":\"" + escape_json(name) + "\""
                + ",\"project_type\":\"" + escape_json(ptype) + "\""
                + ",\"root_path\":\"" + escape_json(root) + "\"}";
        }
        json += "]";
        return dup_cstr(json);
    }
    */
    int32_t vengine_clear_project_index(vEngineHandle* handle, int64_t project_id) {
        if (!handle) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);
        auto* db = handle->engine.getDB();

        if (auto* tbl = db->resolveTable(L"brain.memories")) {
            tbl->deleteRowsWhere(tbl->getColumnIndex(L"project_id"), static_cast<long long>(project_id));
        }
        if (auto* tbl = db->resolveTable(L"brain.source_files")) {
            tbl->deleteRowsWhere(tbl->getColumnIndex(L"project_id"), static_cast<long long>(project_id));
        }
        return 1;
    }

    int32_t vengine_add_source_file(vEngineHandle* handle, int64_t project_id, const char* path_utf8) {
        if (!handle || !path_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.source_files");
        if (!tbl) return 0;

        tbl->addRow({ static_cast<long long>(project_id), utf8_to_wide(path_utf8) });
        return 1;
    }
    /*
    char* vengine_list_source_files(vEngineHandle* handle, int64_t project_id) {
        if (!handle) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.source_files");
        if (!tbl) return dup_cstr("[]");

        std::string json = "[";
        bool first = true;
        for (const auto& row : tbl->getData()) {
            if (const auto* pid = std::get_if<long long>(&row[0])) {
                if (*pid == project_id) {
                    if (!first) json += ",";
                    first = false;
                    json += "\"" + escape_json(wide_to_utf8(std::get<std::wstring>(row[1]))) + "\"";
                }
            }
        }
        json += "]";
        return dup_cstr(json);
    }
    */

    /*
    int32_t vengine_insert_memory(
        vEngineHandle* handle,
        int64_t project_id,
        const char* content_utf8,
        const char* content_type_utf8,
        const float* embedding_ptr,
        size_t embedding_len,
        const char* meta_json_utf8
    ) {
        if (!handle || !content_utf8 || !content_type_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.memories");
        if (!tbl) return 0;

        vValue vec_val = std::monostate{};
        if (embedding_ptr && embedding_len > 0) {
            vec_val = std::vector<float>(embedding_ptr, embedding_ptr + embedding_len);
        }

        vValue json_val = std::monostate{};
        if (meta_json_utf8 && *meta_json_utf8) {
            json_val = vJson{ utf8_to_wide(meta_json_utf8) };
        }

        try {
            tbl->addRow({
                static_cast<long long>(project_id),
                utf8_to_wide(content_utf8),
                utf8_to_wide(content_type_utf8),
                std::move(vec_val),
                std::move(json_val)
                });
            return 1;
        }
        catch (...) {
            return 0;
        }
    }
    */
    /*
    char* vengine_search_memories(
        vEngineHandle* handle,
        int64_t project_id,
        const float* query_vec_ptr,
        size_t query_vec_len,
        size_t top_k,
        double min_similarity
    ) {
        if (!handle || !query_vec_ptr || query_vec_len == 0) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.memories");
        if (!tbl) return dup_cstr("[]");

        std::vector<float> q_vec(query_vec_ptr, query_vec_ptr + query_vec_len);
        int proj_idx = tbl->getColumnIndex(L"project_id");
        auto hits = tbl->searchSimilar(L"embedding_768", q_vec, top_k, min_similarity, proj_idx, static_cast<long long>(project_id));

        const auto& rows = tbl->getData();
        std::string json = "[";
        for (size_t i = 0; i < hits.size(); ++i) {
            if (i > 0) json += ",";
            const auto& row = rows[hits[i].rowIndex];
            std::string content = wide_to_utf8(std::get<std::wstring>(row[1]));
            std::string ctype = wide_to_utf8(std::get<std::wstring>(row[2]));

            json += "{\"content\":\"" + escape_json(content) + "\","
                + "\"content_type\":\"" + escape_json(ctype) + "\","
                + "\"similarity\":" + std::to_string(hits[i].similarity) + "}";
        }
        json += "]";
        return dup_cstr(json);
    }
    */


    int32_t vengine_append_chat(vEngineHandle* handle, int64_t project_id, const char* role, const char* content, size_t max_keep) {
        if (!handle || !role || !content) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.chat_history");
        if (!tbl) return 0;

        tbl->addRow({ static_cast<long long>(project_id), utf8_to_wide(role), utf8_to_wide(content) });

        if (max_keep > 0) {
            // Păstrăm doar ultimele max_keep mesaje pentru acest project_id
            auto& rows = const_cast<std::vector<std::vector<vValue>>&>(tbl->getData());
            size_t count = 0;
            for (const auto& r : rows) {
                if (const auto* pid = std::get_if<long long>(&r[0]); pid && *pid == project_id) count++;
            }
            if (count > max_keep) {
                size_t to_remove = count - max_keep;
                rows.erase(
                    std::remove_if(rows.begin(), rows.end(), [&](const std::vector<vValue>& r) {
                        if (to_remove > 0) {
                            if (const auto* pid = std::get_if<long long>(&r[0]); pid && *pid == project_id) {
                                --to_remove;
                                return true;
                            }
                        }
                        return false;
                        }),
                    rows.end()
                            );
            }
        }
        return 1;
    }

    char* vengine_load_chat_history(vEngineHandle* handle, int64_t project_id, size_t limit) {
        if (!handle) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.chat_history");
        if (!tbl) return dup_cstr("[]");

        std::vector<std::pair<std::string, std::string>> msgs;
        for (const auto& r : tbl->getData()) {
            if (const auto* pid = std::get_if<long long>(&r[0]); pid && *pid == project_id) {
                msgs.emplace_back(
                    wide_to_utf8(std::get<std::wstring>(r[1])),
                    wide_to_utf8(std::get<std::wstring>(r[2]))
                );
            }
        }

        size_t start = msgs.size() > limit ? msgs.size() - limit : 0;
        std::string json = "[";
        for (size_t i = start; i < msgs.size(); ++i) {
            if (i > start) json += ",";
            json += "{\"role\":\"" + escape_json(msgs[i].first) + "\","
                + "\"content\":\"" + escape_json(msgs[i].second) + "\"}";
        }
        json += "]";
        return dup_cstr(json);
    }

    int32_t vengine_clear_chat_history(vEngineHandle* handle, int64_t project_id) {
        if (!handle) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.chat_history");
        if (!tbl) return 0;

        tbl->deleteRowsWhere(tbl->getColumnIndex(L"project_id"), static_cast<long long>(project_id));
        return 1;
    }

    void vengine_free_string(char* str) {
        std::free(str);
    }

    // Înlocuiește vengine_init_cortex + secțiunile Proiecte / Fișiere / Memorii din vengine_ffi.cpp cu:

    int32_t vengine_init_cortex(vEngineHandle* handle) {
        if (!handle) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        auto* db = handle->engine.getDB();
        db->addSchema(L"brain");

        if (!db->resolveTable(L"brain.projects")) {
            auto projects = std::make_unique<vTable>(L"projects");
            projects->addColumn(L"id", vDataType::Integer);
            projects->addColumn(L"name", vDataType::Text);
            projects->addColumn(L"project_type", vDataType::Text);
            projects->addColumn(L"root_path", vDataType::Text);
            projects->addColumn(L"git_remote", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(projects));
        }

        if (!db->resolveTable(L"brain.source_files")) {
            auto files = std::make_unique<vTable>(L"source_files");
            files->addColumn(L"project_id", vDataType::Integer);
            files->addColumn(L"path", vDataType::Text);
            files->addColumn(L"extension", vDataType::Text);
            files->addColumn(L"content_hash", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(files));
        }

        if (!db->resolveTable(L"brain.memories")) {
            auto memories = std::make_unique<vTable>(L"memories");
            memories->addColumn(L"project_id", vDataType::Integer);
            memories->addColumn(L"file_path", vDataType::Text);
            memories->addColumn(L"content", vDataType::Text);
            memories->addColumn(L"content_type", vDataType::Text);
            memories->addColumn(L"embedding_768", vDataType::Vector, 768);
            memories->addColumn(L"meta", vDataType::Json);
            db->addTableToSchema(L"brain", std::move(memories));
        }

        if (!db->resolveTable(L"brain.chat_history")) {
            auto history = std::make_unique<vTable>(L"chat_history");
            history->addColumn(L"project_id", vDataType::Integer);
            history->addColumn(L"role", vDataType::Text);
            history->addColumn(L"content", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(history));
        }

        return 1;
    }

    int64_t vengine_add_project(vEngineHandle* handle, const char* name, const char* project_type, const char* root_path, const char* git_remote) {
        if (!handle || !name || !project_type) return -1;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.projects");
        if (!tbl) return -1;

        long long max_id = 0;
        for (const auto& row : tbl->getData()) {
            if (const auto* id = std::get_if<long long>(&row[0])) {
                if (*id > max_id) max_id = *id;
            }
        }
        long long new_id = max_id + 1;

        vValue root_val = (root_path && *root_path) ? vValue(utf8_to_wide(root_path)) : vValue(std::monostate{});
        vValue git_val = (git_remote && *git_remote) ? vValue(utf8_to_wide(git_remote)) : vValue(std::monostate{});
        tbl->addRow({
            new_id,
            utf8_to_wide(name),
            utf8_to_wide(project_type),
            root_val,
            git_val
            });
        return new_id;
    }

    int32_t vengine_update_project_root(vEngineHandle* handle, int64_t project_id, const char* root_path) {
        if (!handle || !root_path) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.projects");
        if (!tbl) return 0;

        auto& rows = const_cast<std::vector<std::vector<vValue>>&>(tbl->getData());
        for (auto& r : rows) {
            if (const auto* id = std::get_if<long long>(&r[0]); id && *id == project_id) {
                r[3] = (*root_path) ? vValue(utf8_to_wide(root_path)) : vValue(std::monostate{});
                return 1;
            }
        }
        return 0;
    }

    char* vengine_list_projects(vEngineHandle* handle) {
        if (!handle) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.projects");
        if (!tbl) return dup_cstr("[]");

        std::string json = "[";
        const auto& rows = tbl->getData();
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i > 0) json += ",";
            long long id = std::get<long long>(rows[i][0]);
            std::string name = wide_to_utf8(std::get<std::wstring>(rows[i][1]));
            std::string ptype = wide_to_utf8(std::get<std::wstring>(rows[i][2]));
            std::string root = "";
            if (const auto* r = std::get_if<std::wstring>(&rows[i][3])) root = wide_to_utf8(*r);
            std::string git = "";
            if (rows[i].size() > 4) {
                if (const auto* g = std::get_if<std::wstring>(&rows[i][4])) git = wide_to_utf8(*g);
            }

            json += "{\"id\":" + std::to_string(id)
                + ",\"name\":\"" + escape_json(name) + "\""
                + ",\"project_type\":\"" + escape_json(ptype) + "\""
                + ",\"root_path\":" + (root.empty() ? "null" : ("\"" + escape_json(root) + "\""))
                + ",\"git_remote\":" + (git.empty() ? "null" : ("\"" + escape_json(git) + "\"")) + "}";
        }
        json += "]";
        return dup_cstr(json);
    }

    int32_t vengine_upsert_source_file(vEngineHandle* handle, int64_t project_id, const char* path_utf8, const char* ext_utf8, const char* hash_utf8) {
        if (!handle || !path_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.source_files");
        if (!tbl) return 0;

        std::wstring wpath = utf8_to_wide(path_utf8);
        std::wstring wext = ext_utf8 ? utf8_to_wide(ext_utf8) : L"";
        vValue whash = (hash_utf8 && *hash_utf8) ? vValue(utf8_to_wide(hash_utf8)) : vValue(std::monostate{});

        auto& rows = const_cast<std::vector<std::vector<vValue>>&>(tbl->getData());
        for (auto& r : rows) {
            if (const auto* pid = std::get_if<long long>(&r[0]); pid && *pid == project_id) {
                if (const auto* p = std::get_if<std::wstring>(&r[1]); p && *p == wpath) {
                    r[2] = wext;
                    r[3] = whash;
                    return 1;
                }
            }
        }

        tbl->addRow({ static_cast<long long>(project_id), wpath, wext, whash });
        return 1;
    }

    int32_t vengine_delete_source_file(vEngineHandle* handle, int64_t project_id, const char* path_utf8) {
        if (!handle || !path_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.source_files");
        if (!tbl) return 0;

        std::wstring wpath = utf8_to_wide(path_utf8);
        auto& rows = const_cast<std::vector<std::vector<vValue>>&>(tbl->getData());
        rows.erase(
            std::remove_if(rows.begin(), rows.end(), [&](const std::vector<vValue>& r) {
                const auto* pid = std::get_if<long long>(&r[0]);
                const auto* p = std::get_if<std::wstring>(&r[1]);
                return pid && *pid == project_id && p && *p == wpath;
                }),
            rows.end()
                    );
        return 1;
    }

    char* vengine_list_source_files(vEngineHandle* handle, int64_t project_id) {
        if (!handle) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.source_files");
        if (!tbl) return dup_cstr("[]");

        std::string json = "[";
        bool first = true;
        for (const auto& row : tbl->getData()) {
            if (const auto* pid = std::get_if<long long>(&row[0]); pid && *pid == project_id) {
                if (!first) json += ",";
                first = false;
                std::string path = wide_to_utf8(std::get<std::wstring>(row[1]));
                std::string ext = "";
                if (const auto* e = std::get_if<std::wstring>(&row[2])) ext = wide_to_utf8(*e);
                std::string hash = "";
                if (const auto* h = std::get_if<std::wstring>(&row[3])) hash = wide_to_utf8(*h);

                json += "{\"path\":\"" + escape_json(path) + "\""
                    + ",\"extension\":\"" + escape_json(ext) + "\""
                    + ",\"content_hash\":" + (hash.empty() ? "null" : ("\"" + escape_json(hash) + "\"")) + "}";
            }
        }
        json += "]";
        return dup_cstr(json);
    }

    int32_t vengine_delete_file_memories(vEngineHandle* handle, int64_t project_id, const char* file_path_utf8) {
        if (!handle || !file_path_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.memories");
        if (!tbl) return 0;

        std::wstring wpath = utf8_to_wide(file_path_utf8);
        auto& rows = const_cast<std::vector<std::vector<vValue>>&>(tbl->getData());
        rows.erase(
            std::remove_if(rows.begin(), rows.end(), [&](const std::vector<vValue>& r) {
                const auto* pid = std::get_if<long long>(&r[0]);
                const auto* fp = std::get_if<std::wstring>(&r[1]);
                return pid && *pid == project_id && fp && *fp == wpath;
                }),
            rows.end()
                    );
        return 1;
    }

    int32_t vengine_insert_memory(
        vEngineHandle* handle,
        int64_t project_id,
        const char* file_path_utf8,
        const char* content_utf8,
        const char* content_type_utf8,
        const float* embedding_ptr,
        size_t embedding_len,
        const char* meta_json_utf8
    ) {
        if (!handle || !content_utf8 || !content_type_utf8) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.memories");
        if (!tbl) return 0;

        vValue fpath_val = (file_path_utf8 && *file_path_utf8) ? vValue(utf8_to_wide(file_path_utf8)) : vValue(std::monostate{});
        vValue vec_val = std::monostate{};
        if (embedding_ptr && embedding_len > 0) {
            vec_val = std::vector<float>(embedding_ptr, embedding_ptr + embedding_len);
        }
        vValue json_val = std::monostate{};
        if (meta_json_utf8 && *meta_json_utf8) {
            json_val = vJson{ utf8_to_wide(meta_json_utf8) };
        }

        try {
            tbl->addRow({
                static_cast<long long>(project_id),
                std::move(fpath_val),
                utf8_to_wide(content_utf8),
                utf8_to_wide(content_type_utf8),
                std::move(vec_val),
                std::move(json_val)
                });
            return 1;
        }
        catch (...) {
            return 0;
        }
    }

    char* vengine_search_memories(
        vEngineHandle* handle,
        int64_t project_id,
        const float* query_vec_ptr,
        size_t query_vec_len,
        size_t top_k,
        double min_similarity
    ) {
        if (!handle || !query_vec_ptr || query_vec_len == 0) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.memories");
        if (!tbl) return dup_cstr("[]");

        std::vector<float> q_vec(query_vec_ptr, query_vec_ptr + query_vec_len);
        int proj_idx = tbl->getColumnIndex(L"project_id");
        auto hits = tbl->searchSimilar(L"embedding_768", q_vec, top_k, min_similarity, proj_idx, static_cast<long long>(project_id));

        const auto& rows = tbl->getData();
        std::string json = "[";
        for (size_t i = 0; i < hits.size(); ++i) {
            if (i > 0) json += ",";
            const auto& row = rows[hits[i].rowIndex];
            std::string content = wide_to_utf8(std::get<std::wstring>(row[2]));
            std::string ctype = wide_to_utf8(std::get<std::wstring>(row[3]));

            json += "{\"content\":\"" + escape_json(content) + "\","
                + "\"content_type\":\"" + escape_json(ctype) + "\","
                + "\"similarity\":" + std::to_string(hits[i].similarity) + "}";
        }
        json += "]";
        return dup_cstr(json);
    }



} // extern "C"