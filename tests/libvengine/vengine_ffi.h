#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#define VENGINE_API __declspec(dllexport)
#else
#define VENGINE_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

    typedef struct vEngineHandle vEngineHandle;

    VENGINE_API vEngineHandle* vengine_create(void);
    VENGINE_API void           vengine_destroy(vEngineHandle* handle);

    VENGINE_API int32_t        vengine_init_cortex(vEngineHandle* handle);
    VENGINE_API int32_t        vengine_save_state(vEngineHandle* handle, const char* path_utf8);
    VENGINE_API int32_t        vengine_load_state(vEngineHandle* handle, const char* path_utf8);

    // Proiecte
    VENGINE_API int64_t        vengine_add_project(vEngineHandle* handle, const char* name, const char* project_type, const char* root_path, const char* git_remote);
    VENGINE_API int32_t        vengine_update_project_root(vEngineHandle* handle, int64_t project_id, const char* root_path);
    VENGINE_API int32_t        vengine_update_project_system_prompt(vEngineHandle* handle, int64_t project_id, const char* system_prompt_utf8);
    VENGINE_API int32_t        vengine_delete_project(vEngineHandle* handle, int64_t project_id);
    VENGINE_API char* vengine_list_projects(vEngineHandle* handle);

    // Fișiere sursă (cu SHA-256 pentru indexare incrementală)
    VENGINE_API int32_t        vengine_clear_project_index(vEngineHandle* handle, int64_t project_id);
    VENGINE_API int32_t        vengine_upsert_source_file(vEngineHandle* handle, int64_t project_id, const char* path_utf8, const char* ext_utf8, const char* hash_utf8);
    VENGINE_API int32_t        vengine_delete_source_file(vEngineHandle* handle, int64_t project_id, const char* path_utf8);
    VENGINE_API char* vengine_list_source_files(vEngineHandle* handle, int64_t project_id); // [{"path":"...","extension":"...","content_hash":"..."}]

    // Memorii vectoriale (RAG)
    VENGINE_API int32_t        vengine_delete_file_memories(vEngineHandle* handle, int64_t project_id, const char* file_path_utf8);
    VENGINE_API int32_t        vengine_insert_memory(
        vEngineHandle* handle,
        int64_t project_id,
        const char* file_path_utf8,
        const char* content_utf8,
        const char* content_type_utf8,
        const float* embedding_ptr,
        size_t embedding_len,
        const char* meta_json_utf8
    );
    VENGINE_API char* vengine_search_memories(
        vEngineHandle* handle,
        int64_t project_id,
        const float* query_vec_ptr,
        size_t query_vec_len,
        size_t top_k,
        double min_similarity
    );

    // Istoric chat
    VENGINE_API int32_t        vengine_append_chat(vEngineHandle* handle, int64_t project_id, const char* role, const char* content, size_t max_keep);
    VENGINE_API char* vengine_load_chat_history(vEngineHandle* handle, int64_t project_id, size_t limit);
    VENGINE_API int32_t        vengine_clear_chat_history(vEngineHandle* handle, int64_t project_id);

    VENGINE_API void           vengine_free_string(char* str);
    VENGINE_API char* vengine_exec_sql(vEngineHandle* handle, const char* sql_utf8);

    // Decizii de arhitectură (ADR)
    VENGINE_API int64_t        vengine_add_architecture_decision(
        vEngineHandle* handle,
        int64_t project_id,
        const char* title_utf8,
        const char* reason_utf8,
        const char* decision_utf8
    );
    VENGINE_API char* vengine_list_architecture_decisions(vEngineHandle* handle, int64_t project_id);


#ifdef __cplusplus
}
#endif