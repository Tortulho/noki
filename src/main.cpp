#include "ast.hpp"
#include "lexer.hpp"
#include <memory>
#include <vector>
#include "parser.hpp"
#include "interpreter.hpp"
#include "runtimeval.hpp"
#include "runtime.hpp"
#include "runner.hpp"
#include <fstream>
#include <iterator>
#include <filesystem>
#include <system_error>

static int runNoki(int argc, char const *argv[])
{
    //std::cout << "Noki DEVMODE v2.1 'Iterators'\n";

    if (argc == 1) {
        //MODO REPL
        while (true)
        {
            std::string line;
            std::getline(std::cin, line);

            EvalResult result = Runner::run(line);

            if (result.control == FlowControl::EXIT)
            {
                while (runtime.current != &runtime.global)
                {
                    runtime.popEnvironment();
                }

                return EXIT_SUCCESS;
            }

            std::cout << "(if applicable) Result of operation is: ";
            result.value.print();
            std::cout << "\n";
        }
    } else {
        //MODO LER DE UM FILE
        const std::filesystem::path sourcePath =
            std::filesystem::weakly_canonical(
                std::filesystem::absolute(argv[1])
            );

        std::ifstream file(sourcePath);

        if (!file.is_open())
        {
            throw std::runtime_error(
                "Unable to open Noki source file: " +
                sourcePath.string()
            );
        }

        // Imports in this script are resolved relative to this file first.
        runtime.global.setModuleName(sourcePath.generic_string());

        std::string source{
            std::istreambuf_iterator<char>(file),
            std::istreambuf_iterator<char>()
        };

        EvalResult result = Runner::run(source);

        if (result.control == FlowControl::EXIT)
        {
            while (runtime.current != &runtime.global)
            {
                runtime.popEnvironment();
            }

            return EXIT_SUCCESS;
        }

        std::cout << "Program executed.\n";

        return EXIT_SUCCESS;
    }
}

int main(int argc, char const *argv[])
{
    try
    {
        return runNoki(argc, argv);
    }
    catch (const std::exception& error)
    {
        std::cout.flush();
        std::cerr << "RUNTIME ERROR: " << error.what() << "\n";
        return EXIT_FAILURE;
    }
}
