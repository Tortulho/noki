#ifndef NOKILIB_MANAGER
#define NOKILIB_MANAGER

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "lib.hpp"
#include "libinitializer.hpp"
#include "nokiModule.hpp"
#include "runtime/objects/functionRegistry.hpp"

enum class NokiLibraryImportResult
{
    NOT_FOUND,
    IMPORTED,
    EXIT
};

class LibraryManager
{
public:

    explicit LibraryManager(
        RuntimeObjectManager& objectManager,
        FunctionRegistry& functionRegistry
    );

    void registerLibrary(Library library); //regista uma biblioteca

    Library*        findLibrary(const std::string& name); //encontra a lib e permite fazer a consulta das funçoes respetivas
    const Library*  findLibrary(const std::string& name) const;

    bool exists(const std::string& name) const; //se existir a lib devolve true se nao da exit

    bool importLibrary(const std::string& name);
    bool isImported(const std::string& name) const;

    std::filesystem::path resolveNokiLibrary(const std::string& name) const;
    NokiLibraryImportResult importNokiLibrary(
        const std::string& name
    );

private:

    static std::filesystem::path resolveNokiRoot();

    RuntimeObjectManager& objectManager;
    FunctionRegistry& functionRegistry;
    std::unordered_map<std::string, Library> libraries;
    std::unordered_set<std::string> importedLibraries;
    std::unordered_map< std::string,std::unique_ptr<LibraryInitializer> > initializers;
};

#endif 