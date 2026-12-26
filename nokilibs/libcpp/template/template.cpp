#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "template.hpp"
#include "libinitializer.hpp"
#include "runtime.hpp"
#include "runtimeobjectManager.hpp"
#include "runtimeobjectTypeInitializer.hpp"

namespace
{
    constexpr const char* EXAMPLE_TYPE_NAME = "Example";

    class MyLibInitializer final
        : public LibraryInitializer,
          public RuntimeObjectTypeInitializer
    {
    public:
        explicit MyLibInitializer(
            RuntimeObjectManager& manager
        )
            : RuntimeObjectTypeInitializer(
                manager,
                EXAMPLE_TYPE_NAME
            )
        {
            RuntimeObjectType* type = getType();

            if (type == nullptr)
            {
                throw std::runtime_error(
                    "mylib: failed to register the Example type."
                );
            }

            type->registerMethod(
                "describe",
                BuiltinEntry{
                    static_cast<BuiltinFunc>(mylib::describe)
                }
            );
        }
    };
}

namespace mylib
{
    // -----------------------------------------------------------------
    // ExampleObject
    // -----------------------------------------------------------------

    ExampleObject::ExampleObject(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        std::int64_t initialValue
    )
        : RuntimeObject(manager, typeID),
          value(initialValue)
    {
    }

    std::int64_t ExampleObject::getValue() const noexcept
    {
        return value;
    }

    void ExampleObject::setValue(
        std::int64_t newValue
    ) noexcept
    {
        value = newValue;
    }

    // -----------------------------------------------------------------
    // BasicExampleObject
    // -----------------------------------------------------------------

    BasicExampleObject::BasicExampleObject(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        std::int64_t initialValue
    )
        : ExampleObject(manager, typeID, initialValue)
    {
    }

    std::string BasicExampleObject::getDescription() const
    {
        return "BasicExampleObject: " + std::to_string(value);
    }

    std::unique_ptr<RuntimeObject>
    BasicExampleObject::clone() const
    {
        RuntimeObjectManager* manager = getObjectManager();

        if (manager == nullptr)
        {
            return std::make_unique<BasicExampleObject>(
                nullptr,
                getTypeID(),
                value
            );
        }

        return manager->createObject<BasicExampleObject>(
            getTypeID(),
            value
        );
    }

    // -----------------------------------------------------------------
    // ExtendedExampleObject
    // -----------------------------------------------------------------

    ExtendedExampleObject::ExtendedExampleObject(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        std::int64_t initialValue
    )
        : ExampleObject(manager, typeID, initialValue)
    {
    }

    std::string ExtendedExampleObject::getDescription() const
    {
        return "ExtendedExampleObject: " + std::to_string(value);
    }

    std::unique_ptr<RuntimeObject>
    ExtendedExampleObject::clone() const
    {
        RuntimeObjectManager* manager = getObjectManager();

        if (manager == nullptr)
        {
            return std::make_unique<ExtendedExampleObject>(
                nullptr,
                getTypeID(),
                value
            );
        }

        return manager->createObject<ExtendedExampleObject>(
            getTypeID(),
            value
        );
    }

    // -----------------------------------------------------------------
    // Inicialização e funções expostas ao Noki
    // -----------------------------------------------------------------

    std::unique_ptr<LibraryInitializer> createInitializer(
        RuntimeObjectManager& manager
    )
    {
        return std::make_unique<MyLibInitializer>(manager);
    }

    RuntimeValue create(
        const std::vector<RuntimeValue>& args
    )
    {
        // Sobrecarga: create(variantName) usa initialValue = 0.
        // A chamada é encaminhada para a implementação de dois argumentos,
        // mantendo num único local a criação das variantes.
        if (args.size() == 1)
        {
            if (!args[0].is<std::string>())
            {
                throw std::runtime_error(
                    "mylib.create() expects either a variant name, "
                    "or a variant name and an integer value."
                );
            }

            const std::vector<RuntimeValue> defaultArguments
            {
                RuntimeValue(args[0].get<std::string>()),
                RuntimeValue(std::int64_t{0})
            };

            return create(defaultArguments);
        }

        if (args.size() != 2)
        {
            throw std::runtime_error(
                "mylib.create() expects 2 arguments: "
                "a variant name and an integer value."
            );
        }

        if (!args[0].is<std::string>())
        {
            throw std::runtime_error(
                "mylib.create() expects the first argument to be a string."
            );
        }

        if (!args[1].is<std::int64_t>())
        {
            throw std::runtime_error(
                "mylib.create() expects the second argument to be an integer."
            );
        }

        RuntimeObjectType* type =
            runtime.objects.findType(EXAMPLE_TYPE_NAME);

        if (type == nullptr)
        {
            throw std::runtime_error(
                "mylib: Example type is not initialized. "
                "Import the library before creating an object."
            );
        }

        const std::string& variantName =
            args[0].get<std::string>();

        const std::int64_t initialValue =
            args[1].get<std::int64_t>();

        if (variantName == "basic")
        {
            auto object =
                runtime.objects.createObject<BasicExampleObject>(
                    type->getID(),
                    initialValue
                );

            return RuntimeValue::fromObject(std::move(object));
        }

        if (variantName == "extended")
        {
            auto object =
                runtime.objects.createObject<ExtendedExampleObject>(
                    type->getID(),
                    initialValue
                );

            return RuntimeValue::fromObject(std::move(object));
        }

        throw std::runtime_error(
            "mylib.create(): unknown variant '" +
            variantName +
            "'. Expected 'basic' or 'extended'."
        );
    }

    RuntimeValue modify(
        std::vector<RuntimeValue*>& args
    )
    {
        if (args.size() != 2)
        {
            throw std::runtime_error(
                "mylib.modify() expects 2 arguments: "
                "an Example object and a new integer value."
            );
        }

        RuntimeValue* target = args[0];
        RuntimeValue* newValueArgument = args[1];

        if (target == nullptr || !target->isObject())
        {
            throw std::runtime_error(
                "mylib.modify() expects the first argument to be an Example object."
            );
        }

        if (newValueArgument == nullptr ||
            !newValueArgument->is<std::int64_t>())
        {
            throw std::runtime_error(
                "mylib.modify() expects the second argument to be an integer."
            );
        }

        RuntimeObject* runtimeObject =
            target->getObject();

        ExampleObject* object =
            dynamic_cast<ExampleObject*>(runtimeObject);

        if (object == nullptr)
        {
            throw std::runtime_error(
                "mylib.modify() received an incompatible object."
            );
        }

        // Altera a instância original, sem criar nem copiar um objecto.
        object->setValue(
            newValueArgument->get<std::int64_t>()
        );

        return RuntimeValue(nullptr);
    }

    RuntimeValue describe(
        const std::vector<RuntimeValue>& args
    )
    {
        // args[0] é sempre o objecto receptor. A segunda forma recebe
        // um prefixo textual como argumento adicional.
        if (args.size() != 1 && args.size() != 2)
        {
            throw std::runtime_error(
                "Example.describe() expects either no arguments "
                "or one string prefix."
            );
        }

        if (args.size() == 2 && !args[1].is<std::string>())
        {
            throw std::runtime_error(
                "Example.describe() prefix overload expects a string."
            );
        }

        if (!args[0].isObject())
        {
            throw std::runtime_error(
                "Example.describe() expects an Example object."
            );
        }

        const RuntimeObject* runtimeObject =
            args[0].getObject();

        const ExampleObject* object =
            dynamic_cast<const ExampleObject*>(runtimeObject);

        if (object == nullptr)
        {
            throw std::runtime_error(
                "Example.describe() received an incompatible object."
            );
        }

        // A chamada virtual escolhe a implementação concreta:
        // BasicExampleObject ou ExtendedExampleObject.
        const std::string description = object->getDescription();

        // Sobrecarga: describe(prefix) acrescenta um prefixo à descrição.
        if (args.size() == 2)
        {
            return RuntimeValue(
                args[1].get<std::string>() + ": " + description
            );
        }

        return RuntimeValue(description);
    }
}

Library createMyLibLibrary()
{
    return Library
    {
        "mylib",
        {
            {
                "create",
                BuiltinEntry{
                    static_cast<BuiltinFunc>(mylib::create)
                }
            },
            {
                "modify",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(mylib::modify)
                }
            }
        },
        {},
        mylib::createInitializer
    };
}
