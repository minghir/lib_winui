
#include "ui\vDbApp.hpp"

#include "dbConnection.hpp"
#include "odbcConnection.hpp"
#include "dbfConnection.hpp"
#include "csvConnection.hpp"

#include "vdb_engine\vLocalQueryProvider.hpp"
#include "vdb_engine\vSqlShell.hpp"
#include "vdb_engine\vEngine.hpp"
#include "vdb_engine\vDataLoader.hpp"

#include<iostream>
#include <sstream>







class myApp : public vApp {
public:
    myApp(HINSTANCE hInstance) :vApp(hInstance) { setRunMode(RunMode::CONSOLE); };
    ~myApp() {};

    bool initConsole() override {
        vEngine engine;
        engine.init();

        // ... codul tău existent cu DBF ...

        vLocalQueryProvider localProv(engine);
        vSqlShell shell(localProv);
        shell.executeShellCommand(L"/load ./vdb/date.vdb");

        // --- TEST VECTOR + JSON (după /load, ca să nu fie suprascris) ---
        engine.getDB()->addSchema(L"brain");

        auto memoriesTable = std::make_unique<vTable>(L"memories");
        memoriesTable->addColumn(L"id", vDataType::Integer);
        memoriesTable->addColumn(L"project_id", vDataType::Integer);
        memoriesTable->addColumn(L"content", vDataType::Text);
        memoriesTable->addColumn(L"content_type", vDataType::Text);
        memoriesTable->addColumn(L"embedding_768", vDataType::Vector, 4);
        memoriesTable->addColumn(L"meta", vDataType::Json);

        memoriesTable->addRow({
            1,
            10,
            L"Funcția parseSelect sparge interogarea SQL în clauze.",
            L"function",
            std::vector<float>{ 0.9f, 0.1f, 0.0f, 0.0f },
            vJson{ LR"({"file":"SqlQueryParser.cpp","line":310})" }
            });

        memoriesTable->addRow({
            2,
            10,
            L"vStorageManager serializează tabelele în format binar VDB1.",
            L"source_code",
            std::vector<float>{ 0.1f, 0.9f, 0.0f, 0.0f },
            vJson{ LR"({"file":"vStorageManager.hpp","line":45})" }
            });

        memoriesTable->addRow({
            3,
            20,
            L"RedApp gestionează tab-urile editorului în egui.",
            L"source_code",
            std::vector<float>{ 0.88f, 0.12f, 0.0f, 0.0f },
            vJson{ LR"({"file":"app.rs","line":72})" }
            });

        engine.getDB()->addTableToSchema(L"brain", std::move(memoriesTable));

        // Test căutare vectorială în C++
        if (vTable* tbl = engine.getDB()->resolveTable(L"brain.memories")) {
            int projCol = tbl->getColumnIndex(L"project_id");
            std::vector<float> queryVec = { 0.85f, 0.15f, 0.0f, 0.0f };
            auto hits = tbl->searchSimilar(L"embedding_768", queryVec, 2, 0.5, projCol, 10);

            for (const auto& hit : hits) {
                const auto& row = tbl->getData()[hit.rowIndex];
                LOG_INFO(L"[VECTOR HIT] row=" + std::to_wstring(hit.rowIndex) +
                    L" sim=" + std::to_wstring(hit.similarity) +
                    L" -> " + std::get<std::wstring>(row[2]));
            }
        }
        // --- END TEST ---

        shell.run(); // Această metodă blochează până la 'exit'
        return true;
    }
};
  


int main(int argc, char* argv[]) {
    // Obținem HINSTANCE pentru vApp (main nu îl primește ca argument)
    HINSTANCE hInstance = GetModuleHandle(NULL);

    // Inițializăm aplicația în modul Consola
    myApp app(hInstance);

    // ConsoleManager::initialize() va detecta că Subsystem e deja Console
    app.startConsole();

    // Rulăm logica (nCmdShow e de obicei SW_SHOW la consolă)
    return app.run(SW_SHOW);
}