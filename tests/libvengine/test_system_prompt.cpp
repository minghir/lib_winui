#include "vengine_ffi.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<typename T>
void write_value(std::ofstream& out, T value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

void write_text(std::ofstream& out, const std::wstring& text) {
    write_value(out, static_cast<std::uint32_t>(text.size()));
    out.write(reinterpret_cast<const char*>(text.data()), text.size() * sizeof(wchar_t));
}

void write_legacy_database(const std::filesystem::path& path) {
    std::ofstream out(path, std::ios::binary);
    check(out.is_open(), "Cannot create legacy database");
    out.write("VDB1", 4);
    write_value(out, std::uint32_t{1});
    write_text(out, L"brain");
    write_value(out, std::uint32_t{1});
    write_text(out, L"projects");
    write_value(out, std::uint32_t{5});
    const wchar_t* names[] = {L"id", L"name", L"project_type", L"root_path", L"git_remote"};
    for (int i = 0; i < 5; ++i) {
        write_text(out, names[i]);
        write_value(out, i == 0 ? 1 : 0);
        write_value(out, 0);
        write_value(out, 0);
        write_value(out, true);
    }
    write_value(out, std::uint32_t{1});
    write_value(out, std::uint8_t{4});
    write_value(out, std::int64_t{42});
    write_value(out, std::uint8_t{1});
    write_text(out, L"legacy");
    write_value(out, std::uint8_t{1});
    write_text(out, L"chat");
    write_value(out, std::uint8_t{0});
    write_value(out, std::uint8_t{0});
    check(out.good(), "Cannot write legacy database");
}

std::string projects(vEngineHandle* handle) {
    char* result = vengine_list_projects(handle);
    check(result != nullptr, "Cannot list projects");
    std::string json(result);
    vengine_free_string(result);
    return json;
}

void reopen(vEngineHandle*& handle, const std::string& path) {
    vengine_destroy(handle);
    handle = vengine_create();
    check(handle != nullptr, "Cannot create vEngine");
    check(vengine_load_state(handle, path.c_str()) == 1, "Cannot load database");
    check(vengine_init_cortex(handle) == 1, "Cannot initialize database");
}

void test_new_database(const std::string& path) {
    vEngineHandle* handle = vengine_create();
    check(handle != nullptr, "Cannot create vEngine");
    check(vengine_init_cortex(handle) == 1, "Cannot initialize database");
    const auto id = vengine_add_project(handle, "chat", "chat", "", "");
    const auto other = vengine_add_project(handle, "other", "chat", "", "");
    check(id >= 0 && other != id, "Cannot add projects");
    const std::string persona = u8"Rol: traduc\u0103tor\n\"Rom\u00e2n\u0103\"";
    check(vengine_update_project_system_prompt(handle, id, persona.c_str()) == 1, "Cannot update prompt");
    check(vengine_update_project_system_prompt(handle, -1, "missing") == 0, "Invalid project accepted");
    check(projects(handle).find(u8"Rol: traduc\u0103tor\\n\\\"Rom\u00e2n\u0103\\\"") != std::string::npos, "Prompt was not listed");
    check(vengine_save_state(handle, path.c_str()) == 1, "Cannot save database");
    reopen(handle, path);
    check(projects(handle).find(u8"Rol: traduc\u0103tor\\n\\\"Rom\u00e2n\u0103\\\"") != std::string::npos, "Prompt did not persist");
    check(vengine_update_project_system_prompt(handle, id, "") == 1, "Cannot clear prompt");
    check(projects(handle).find("\"system_prompt\":\"") == std::string::npos, "Prompt was not cleared");
    check(vengine_update_project_system_prompt(handle, id, nullptr) == 1, "Cannot clear prompt with null");
    vengine_destroy(handle);
}

void test_legacy_database(const std::filesystem::path& path) {
    write_legacy_database(path);
    vEngineHandle* handle = vengine_create();
    check(handle != nullptr, "Cannot create vEngine");
    check(vengine_load_state(handle, path.string().c_str()) == 1, "Cannot load legacy database");
    check(vengine_init_cortex(handle) == 1, "Cannot migrate legacy database");
    check(projects(handle).find("\"id\":42") != std::string::npos, "Legacy project missing");
    check(vengine_update_project_system_prompt(handle, 42, "persona") == 1, "Cannot update migrated project");
    check(vengine_add_project(handle, "new", "chat", "", "") == 43, "Cannot add project after migration");
    check(vengine_save_state(handle, path.string().c_str()) == 1, "Cannot save migrated database");
    reopen(handle, path.string());
    check(projects(handle).find("\"system_prompt\":\"persona\"") != std::string::npos, "Migrated prompt did not persist");
    vengine_destroy(handle);
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    try {
        const std::filesystem::path directory(argv[1]);
        test_new_database((directory / "prompt-test.vdb").string());
        test_legacy_database(directory / "legacy-test.vdb");
        std::filesystem::remove(directory / "prompt-test.vdb");
        std::filesystem::remove(directory / "legacy-test.vdb");
        std::cout << "System prompt and legacy migration tests passed.\n";
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
