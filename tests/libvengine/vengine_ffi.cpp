// vengine_ffi.cpp
#include "vengine_ffi.h"
#include "../../src/vdb_engine/vEngine.hpp"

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

static std::string make_sql_error_json(const std::string& msg) {
    return "{\"ok\":false,\"columns\":[],\"rows\":[],\"message\":\"" + escape_json(msg) + "\"}";
}

static std::string vvalue_to_utf8(const vValue& val) {
    if (std::holds_alternative<std::monostate>(val)) {
        return "NULL";
    }
    if (const auto* i = std::get_if<long long>(&val)) {
        return std::to_string(*i);
    }
    if (const auto* i32 = std::get_if<int>(&val)) {
        return std::to_string(*i32);
    }
    if (const auto* d = std::get_if<double>(&val)) {
        return std::to_string(*d);
    }
    if (const auto* b = std::get_if<bool>(&val)) {
        return *b ? "true" : "false";
    }
    if (const auto* s = std::get_if<std::wstring>(&val)) {
        return wide_to_utf8(*s);
    }
    if (const auto* j = std::get_if<vJson>(&val)) {
        return wide_to_utf8(j->raw);
    }
    if (const auto* vec = std::get_if<std::vector<float>>(&val)) {
        return "<vec:" + std::to_string(vec->size()) + ">";
    }
    return "";
}

static std::wstring trim_sql_wstring(std::wstring s) {
    auto is_space = [](wchar_t ch) {
        return ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n' || ch == L';';
        };
    while (!s.empty() && is_space(s.front())) s.erase(s.begin());
    while (!s.empty() && is_space(s.back())) s.pop_back();
    return s;
}

static std::wstring to_upper_ascii(const std::wstring& s) {
    std::wstring out = s;
    for (wchar_t& ch : out) {
        if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - L'a' + L'A');
    }
    return out;
}

static char* query_result_to_json_cstr(const QueryResult& res) {
    if (!res.success) {
        std::string err = res.errorMessage.empty()
            ? "Eroare la execuția interogării SQL"
            : wide_to_utf8(res.errorMessage);
        return dup_cstr(make_sql_error_json(err));
    }

    std::string json = "{\"ok\":true,\"columns\":[";
    const size_t col_count = !res.aliases.empty() ? res.aliases.size() : res.columns.size();
    for (size_t c = 0; c < col_count; ++c) {
        if (c > 0) json += ",";
        std::wstring col_name = !res.aliases.empty() ? res.aliases[c] : res.columns[c].name;
        json += "\"" + escape_json(wide_to_utf8(col_name)) + "\"";
    }
    json += "],\"rows\":[";

    for (size_t r = 0; r < res.data.size(); ++r) {
        if (r > 0) json += ",";
        json += "[";
        for (size_t c = 0; c < res.data[r].size(); ++c) {
            if (c > 0) json += ",";
            json += "\"" + escape_json(vvalue_to_utf8(res.data[r][c])) + "\"";
        }
        json += "]";
    }

    json += "],\"message\":\"Rows: " + std::to_string(res.rowCount)
        + " (" + std::to_string(res.executionTimeMs) + " ms)\"}";
    return dup_cstr(json);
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

    int32_t vengine_append_chat(vEngineHandle* handle, int64_t project_id, const char* role, const char* content, size_t max_keep) {
        if (!handle || !role || !content) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.chat_history");
        if (!tbl) return 0;

        tbl->addRow({ static_cast<long long>(project_id), utf8_to_wide(role), utf8_to_wide(content) });

        if (max_keep > 0) {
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
            projects->addColumn(L"system_prompt", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(projects));
        }
        else {
            vTable* projects = db->resolveTable(L"brain.projects");
            if (projects->getColumnIndex(L"system_prompt") < 0) {
                projects->addColumn(L"system_prompt", vDataType::Text);
                auto& rows = const_cast<std::vector<std::vector<vValue>>&>(projects->getData());
                for (auto& row : rows) {
                    row.emplace_back(std::monostate{});
                }
            }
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

        if (!db->resolveTable(L"brain.architecture_decisions")) {
            auto adrs = std::make_unique<vTable>(L"architecture_decisions");
            adrs->addColumn(L"id", vDataType::Integer);
            adrs->addColumn(L"project_id", vDataType::Integer);
            adrs->addColumn(L"title", vDataType::Text);
            adrs->addColumn(L"reason", vDataType::Text);
            adrs->addColumn(L"decision", vDataType::Text);
            db->addTableToSchema(L"brain", std::move(adrs));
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
            git_val,
            vValue(std::monostate{})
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

    int32_t vengine_update_project_system_prompt(vEngineHandle* handle, int64_t project_id, const char* system_prompt_utf8) {
        if (!handle) return 0;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.projects");
        if (!tbl) return 0;
        const int prompt_index = tbl->getColumnIndex(L"system_prompt");
        if (prompt_index < 0) return 0;

        auto& rows = const_cast<std::vector<std::vector<vValue>>&>(tbl->getData());
        for (auto& row : rows) {
            if (!row.empty()) {
                if (const auto* id = std::get_if<long long>(&row[0]); id && *id == project_id) {
                    if (static_cast<size_t>(prompt_index) >= row.size()) return 0;
                    row[prompt_index] = (system_prompt_utf8 && *system_prompt_utf8)
                        ? vValue(utf8_to_wide(system_prompt_utf8))
                        : vValue(std::monostate{});
                    return 1;
                }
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

            std::string sys_prompt = "";
            const int prompt_index = tbl->getColumnIndex(L"system_prompt");
            if (prompt_index >= 0 && static_cast<size_t>(prompt_index) < rows[i].size()) {
                if (const auto* sp = std::get_if<std::wstring>(&rows[i][prompt_index])) sys_prompt = wide_to_utf8(*sp);
            }

            json += "{\"id\":" + std::to_string(id)
                + ",\"name\":\"" + escape_json(name) + "\""
                + ",\"project_type\":\"" + escape_json(ptype) + "\""
                + ",\"root_path\":" + (root.empty() ? "null" : ("\"" + escape_json(root) + "\""))
                + ",\"git_remote\":" + (git.empty() ? "null" : ("\"" + escape_json(git) + "\""))
                + ",\"system_prompt\":" + (sys_prompt.empty() ? "null" : ("\"" + escape_json(sys_prompt) + "\"")) + "}";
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

    char* vengine_exec_sql(vEngineHandle* handle, const char* sql_utf8) {
        if (!handle || !sql_utf8) {
            return dup_cstr(make_sql_error_json("Handle sau SQL invalid"));
        }

        std::lock_guard<std::mutex> lock(handle->mtx);
        std::wstring cleaned = trim_sql_wstring(utf8_to_wide(sql_utf8));
        if (cleaned.empty()) {
            return dup_cstr(make_sql_error_json("Interogare SQL goală"));
        }

        std::wstring upper = to_upper_ascii(cleaned);

        try {
            QueryResult res;

            if (upper == L"SHOW TABLES" || upper == L"\\DT" || upper == L"/TABLES") {
                res = handle->engine.getSchemaCatalog();
            }
            else if (upper.rfind(L"DESCRIBE ", 0) == 0 || upper.rfind(L"DESC ", 0) == 0) {
                size_t space_pos = cleaned.find(L' ');
                std::wstring table_name = (space_pos == std::wstring::npos)
                    ? L""
                    : trim_sql_wstring(cleaned.substr(space_pos + 1));
                if (table_name.empty()) {
                    return dup_cstr(make_sql_error_json("Sintaxă: DESC <nume_tabel>"));
                }
                res = handle->engine.describeTable(table_name);
            }
            else if (upper.rfind(L"\\D ", 0) == 0) {
                std::wstring table_name = trim_sql_wstring(cleaned.substr(2));
                if (table_name.empty()) {
                    return dup_cstr(make_sql_error_json("Sintaxă: \\d <nume_tabel>"));
                }
                res = handle->engine.describeTable(table_name);
            }
            else {
                res = handle->engine.executeQuery(cleaned);
            }

            return query_result_to_json_cstr(res);
        }
        catch (const std::exception& ex) {
            return dup_cstr(make_sql_error_json(ex.what()));
        }
        catch (...) {
            return dup_cstr(make_sql_error_json("Eroare necunoscută la execuția SQL"));
        }
    }

    int64_t vengine_add_architecture_decision(
        vEngineHandle* handle,
        int64_t project_id,
        const char* title_utf8,
        const char* reason_utf8,
        const char* decision_utf8
    ) {
        if (!handle || !title_utf8 || !reason_utf8 || !decision_utf8) return -1;
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.architecture_decisions");
        if (!tbl) return -1;

        long long max_id = 0;
        for (const auto& row : tbl->getData()) {
            if (!row.empty()) {
                if (const auto* id = std::get_if<long long>(&row[0])) {
                    if (*id > max_id) max_id = *id;
                }
            }
        }
        long long new_id = max_id + 1;

        tbl->addRow({
            new_id,
            static_cast<long long>(project_id),
            utf8_to_wide(title_utf8),
            utf8_to_wide(reason_utf8),
            utf8_to_wide(decision_utf8)
            });
        return new_id;
    }

    char* vengine_list_architecture_decisions(vEngineHandle* handle, int64_t project_id) {
        if (!handle) return dup_cstr("[]");
        std::lock_guard<std::mutex> lock(handle->mtx);

        vTable* tbl = handle->engine.getDB()->resolveTable(L"brain.architecture_decisions");
        if (!tbl) return dup_cstr("[]");

        std::string json = "[";
        bool first = true;
        for (const auto& row : tbl->getData()) {
            if (row.size() < 5) continue;
            const auto* pid = std::get_if<long long>(&row[1]);
            if (!pid || *pid != project_id) continue;

            if (!first) json += ",";
            first = false;

            long long id = 0;
            if (const auto* id_ptr = std::get_if<long long>(&row[0])) id = *id_ptr;

            std::string title;
            if (const auto* t = std::get_if<std::wstring>(&row[2])) title = wide_to_utf8(*t);

            std::string reason;
            if (const auto* r = std::get_if<std::wstring>(&row[3])) reason = wide_to_utf8(*r);

            std::string decision;
            if (const auto* d = std::get_if<std::wstring>(&row[4])) decision = wide_to_utf8(*d);

            json += "{\"id\":" + std::to_string(id)
                + ",\"project_id\":" + std::to_string(*pid)
                + ",\"title\":\"" + escape_json(title) + "\""
                + ",\"reason\":\"" + escape_json(reason) + "\""
                + ",\"decision\":\"" + escape_json(decision) + "\"}";
        }
        json += "]";
        return dup_cstr(json);
    }



} // extern "C"
