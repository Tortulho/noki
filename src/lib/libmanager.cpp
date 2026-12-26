#include <stdexcept>
#include <string>
#include <unordered_map>
#include "lib.hpp"
#include "libmanager.hpp"
#include "runtimeobjectManager.hpp"

#include <fstream>
#include <iterator>
#include <vector>
#include <exception>
#include <cstdlib>
#include <filesystem>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

#include "ast.hpp"
#include "environment.hpp"
#include "interpreter.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "runtime.hpp"

/*

import dummy
    ↓
library existe?
    ↓
já importada?
    ↓
initializerFactory()
    ↓
RuntimeObjectTypeInitializer
    ↓
constructor → registerType()
    ↓
success
    ↓
guardar unique_ptr no LibraryManager
    ↓
marcar imported

*/

namespace
{
    namespace fs = std::filesystem;

    /*
     * Obtém o caminho do executável em execução, não o diretório
     * de trabalho a partir do qual o utilizador lançou o Noki.
     */
    fs::path getExecutablePath()
    {
#ifdef _WIN32
        std::vector<wchar_t> buffer(32768);

        const DWORD length = GetModuleFileNameW(
            nullptr,
            buffer.data(),
            static_cast<DWORD>(buffer.size())
        );

        if (length == 0 || length >= buffer.size())
        {
            throw std::runtime_error(
                "Unable to determine Noki executable path."
            );
        }

        return fs::path(
            std::wstring(buffer.data(), length)
        );
#elif defined(__linux__)
        std::error_code error;

        fs::path executable = fs::read_symlink(
            "/proc/self/exe",
            error
        );

        if (error)
        {
            throw std::runtime_error(
                "Unable to determine Noki executable path: " +
                error.message()
            );
        }

        return fs::weakly_canonical(executable);
#else
        throw std::runtime_error(
            "Automatic Noki path detection is not supported on this platform. "
            "Set NOKI_HOME to the Noki project or installation directory."
        );
#endif
    }

    bool isNokiRoot(const fs::path& path)
    {
        std::error_code error;

        const fs::path libraryDirectory =
            path / "nokilibs" / "libnoki";

        return fs::is_directory(libraryDirectory, error) && !error;
    }
}

LibraryManager::LibraryManager(
    RuntimeObjectManager& objectManager,
    FunctionRegistry& functionRegistry
)
    : objectManager(objectManager),
      functionRegistry(functionRegistry)
{}

void LibraryManager::registerLibrary(Library library)
{
    if (libraries.find(library.name) != libraries.end()) {
        throw std::runtime_error(
            "Critical error: library '" +
            library.name +
            "' is already registered."
        );
    }

    const std::string name = library.name;

    libraries.emplace(
        name,
        std::move(library)
    );
}

Library* LibraryManager::findLibrary(const std::string& name)
{
    auto it = libraries.find(name);

    if (it == libraries.end()) return nullptr;

    return &it->second;
}

const Library* LibraryManager::findLibrary(const std::string& name) const
{
    auto it = libraries.find(name);

    if (it == libraries.end()) return nullptr;

    return &it->second;
}

bool LibraryManager::exists(const std::string& name) const
{
    auto it = libraries.find(name);

    if (it == libraries.end()) return false;

    return true;
}

bool LibraryManager::importLibrary(
    const std::string& name
)
{
    if (!exists(name)) return false;
    if (isImported(name)) return true;

    Library* library = findLibrary(name);

    if (library == nullptr) return false;

    std::unique_ptr<LibraryInitializer> initializer;

    if (library->initializerFactory != nullptr)
    {
        initializer = library->initializerFactory(objectManager);

        if (initializer == nullptr) {
            throw std::runtime_error(
                "Library '" + name +
                "' failed to initialize: "
                "initializer factory returned null."
            );
        }
    }

    if (initializer != nullptr)
    {
        initializers.emplace(
            name,
            std::move(initializer)
        );
    }

    importedLibraries.insert(name);

    return true;
}

bool LibraryManager::isImported(const std::string& name) const
{
    auto it = importedLibraries.find(name);

    if (it == importedLibraries.end()) return false;

    return true;
}

std::filesystem::path LibraryManager::resolveNokiRoot()
{
    namespace fs = std::filesystem;

    // 1. Explicit path: useful for custom installations and WSL.
    if (const char* environment = std::getenv("NOKI_HOME"))
    {
        if (*environment != '\0')
        {
            std::error_code error;
            fs::path root = fs::weakly_canonical(
                fs::absolute(fs::path(environment)),
                error
            );

            if (error || !isNokiRoot(root))
            {
                throw std::runtime_error(
                    "NOKI_HOME does not point to a valid Noki root "
                    "(expected nokilibs/libnoki): " +
                    std::string(environment)
                );
            }

            return root;
        }
    }

    // 2. Automatic detection: executable directory, then its parents.
    fs::path current = getExecutablePath().parent_path();

    while (!current.empty())
    {
        if (isNokiRoot(current))
            return fs::weakly_canonical(current);

        const fs::path parent = current.parent_path();

        if (parent == current)
            break;

        current = parent;
    }

    // 3. Development fallback: current working directory and its parents.
    current = fs::current_path();

    while (!current.empty())
    {
        if (isNokiRoot(current))
            return fs::weakly_canonical(current);

        const fs::path parent = current.parent_path();

        if (parent == current)
            break;

        current = parent;
    }

    throw std::runtime_error(
        "Unable to locate Noki libraries. Expected "
        "nokilibs/libnoki beside the executable or in a parent directory. "
        "Set NOKI_HOME to the Noki root directory."
    );
}

std::filesystem::path LibraryManager::resolveNokiLibrary(
    const std::string& name
) const
{
    namespace fs = std::filesystem;

    if (name.empty())
    {
        throw std::runtime_error(
            "Noki library name cannot be empty."
        );
    }

    // Import names identify a module, not an arbitrary filesystem path.
    const fs::path moduleName(name);

    if (moduleName.is_absolute() ||
        moduleName.has_parent_path() ||
        moduleName.filename() != moduleName ||
        name == "." ||
        name == "..")
    {
        throw std::runtime_error(
            "Invalid Noki library name: " + name
        );
    }

    // 1. Resolve relative to the source file containing the import.
    // Noki library environments already store their canonical source path.
    // main.cpp sets the same information for the main script.
    fs::path importingDirectory;

    if (runtime.current != nullptr)
    {
        const std::string& modulePath =
            runtime.current->getModuleName();

        if (!modulePath.empty() && modulePath != "<main>")
        {
            std::error_code error;
            const fs::path sourcePath =
                fs::weakly_canonical(fs::path(modulePath), error);

            if (!error && fs::is_regular_file(sourcePath, error) && !error)
                importingDirectory = sourcePath.parent_path();
        }
    }

    // REPL and callers without a source-file identity use the working directory.
    if (importingDirectory.empty())
        importingDirectory = fs::current_path();

    const fs::path localPath =
        importingDirectory / (name + ".noki");

    std::error_code error;

    if (fs::exists(localPath, error) && !error)
    {
        if (!fs::is_regular_file(localPath, error) || error)
        {
            throw std::runtime_error(
                "Local Noki module is not a regular file: " +
                localPath.string()
            );
        }

        return fs::weakly_canonical(localPath);
    }

    // 2. Fall back to the installation-wide standard library.
    const fs::path root = resolveNokiRoot();
    const fs::path libraryPath =
        root / "nokilibs" / "libnoki" / (name + ".noki");

    error.clear();

    if (!fs::exists(libraryPath, error) || error)
    {
        throw std::runtime_error(
            "Noki module not found. Checked local path '" +
            localPath.string() +
            "' and library path '" +
            libraryPath.string() + "'."
        );
    }

    if (!fs::is_regular_file(libraryPath, error) || error)
    {
        throw std::runtime_error(
            "Noki library path is not a regular file: " +
            libraryPath.string()
        );
    }

    return fs::weakly_canonical(libraryPath);
}

NokiLibraryImportResult LibraryManager::importNokiLibrary(const std::string& name)
{
    if (isImported(name))
        return NokiLibraryImportResult::IMPORTED;

    if (exists(name))
        return NokiLibraryImportResult::NOT_FOUND;

    const std::filesystem::path path =
        resolveNokiLibrary(name);

    std::ifstream file(path);

    if (!file.is_open())
    {
        throw std::runtime_error(
            "Failed to open Noki library: " +
            path.string()
        );
    }

    std::string source{
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    };

    std::vector<Token> tokens;

    Token::tokenize(
        source,
        tokens
    );

    Parser parser(tokens);

    auto ast = parser.parse();

    if (ast == nullptr)
    {
        throw std::runtime_error(
            "Failed to parse Noki library: " +
            path.string()
        );
    }

    auto environment =
        std::make_unique<Environment>(
            nullptr,
            path.generic_string(),
            &functionRegistry,
            true
        );

    auto module =
        std::make_unique<NokiModule>(
            name,
            path,
            std::move(source),
            std::move(ast),
            std::move(environment)
        );

    NokiModule* modulePtr =
        module.get();

    Library library;

    library.name = name;

    library.nokiModules.emplace(
        name,
        std::move(module)
    );

    libraries.emplace(
        name,
        std::move(library)
    );

    Runtime* runtimeInstance = &runtime;

    Environment* previousEnvironment =
        runtimeInstance->current;

    runtimeInstance->current =
        modulePtr->getEnvironment();

    try
    {
        EvalResult result =
            Interpreter::eval(
                *modulePtr->getAST()
            );

        // EXIT é um fluxo válido da linguagem.
        // Restaurar o ambiente anterior e propagar.
        if (result.control == FlowControl::EXIT)
        {
            runtimeInstance->current =
                previousEnvironment;

            return NokiLibraryImportResult::EXIT;
        }

        // Os restantes fluxos continuam inválidos
        // quando escapam da execução do módulo.
        if (result.control != FlowControl::NONE)
        {
            throw std::runtime_error(
                "Invalid control flow escaped "
                "Noki library '" +
                name +
                "'."
            );
        }
    }
    catch (...)
    {
        const std::exception_ptr originalException =
            std::current_exception();

        // Guardar os IDs antes de destruir o módulo.
        auto classTypeIDs =
            modulePtr->getEnvironment()->takeNokiClassTypeIDs();

        runtimeInstance->current =
            previousEnvironment;

        // Destruir o ambiente e as definições canónicas da
        // biblioteca antes de remover os respetivos tipos.
        libraries.erase(name);

        bool rollbackFailed = false;

        for (const RuntimeObjectTypeID typeID : classTypeIDs)
        {
            if (!objectManager.unregisterType(typeID))
                rollbackFailed = true;
        }

        if (rollbackFailed)
        {
            throw std::runtime_error(
                "Critical error: failed to roll back "
                "Noki class type registrations."
            );
        }

        std::rethrow_exception(originalException);
    }

    runtimeInstance->current =
        previousEnvironment;

    importedLibraries.insert(name);

    return NokiLibraryImportResult::IMPORTED;
}
