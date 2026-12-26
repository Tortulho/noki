#include "array.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "libinitializer.hpp"
#include "runtime.hpp"
#include "runtimeobjectManager.hpp"
#include "runtimeobjectTypeInitializer.hpp"
#include "nokiClassInstance.hpp"

namespace
{
    array::Array* nativeArrayFromObject(RuntimeObject* object) noexcept
    {
        if (object == nullptr)
            return nullptr;

        if (auto* native = dynamic_cast<array::Array*>(object))
            return native;

        auto* instance = dynamic_cast<NokiClassInstance*>(object);
        if (instance == nullptr)
            return nullptr;

        RuntimeValue* field = instance->findField("_native");
        if (field == nullptr || !field->isObject())
            return nullptr;

        return dynamic_cast<array::Array*>(field->getObject());
    }

    const array::Array* nativeArrayFromObject(
        const RuntimeObject* object
    ) noexcept
    {
        if (object == nullptr)
            return nullptr;

        if (const auto* native = dynamic_cast<const array::Array*>(object))
            return native;

        const auto* instance = dynamic_cast<const NokiClassInstance*>(object);
        if (instance == nullptr)
            return nullptr;

        const RuntimeValue* field = instance->findField("_native");
        if (field == nullptr || !field->isObject())
            return nullptr;

        return dynamic_cast<const array::Array*>(field->getObject());
    }

    RuntimeValue makeInt(INT value)
    {
        return RuntimeValue(RTValue{value});
    }

    RuntimeValue makeFloat(FLT value)
    {
        return RuntimeValue(RTValue{value});
    }

    RuntimeValue makeBool(BOOL value)
    {
        return RuntimeValue(RTValue{value});
    }

    RuntimeValue makeString(STR value)
    {
        return RuntimeValue(RTValue{std::move(value)});
    }

    RuntimeValue& requireArgument(
        std::vector<RuntimeValue*>& args,
        std::size_t index,
        const char* functionName
    )
    {
        if (index >= args.size() || args[index] == nullptr)
        {
            throw std::runtime_error(
                STR(functionName) + ": missing or invalid argument."
            );
        }

        return *args[index];
    }

    array::Array* requireArray(
        RuntimeValue& value,
        const char* functionName
    )
    {
        array::Array* object = array::getARRAY(value);

        if (object == nullptr)
        {
            throw std::runtime_error(
                STR(functionName) + ": expected a native Array object."
            );
        }

        return object;
    }

    const array::Array* requireArray(
        const RuntimeValue& value,
        const char* functionName
    )
    {
        const array::Array* object = array::getARRAY(value);

        if (object == nullptr)
        {
            throw std::runtime_error(
                STR(functionName) + ": expected a native Array object."
            );
        }

        return object;
    }

    INT requireInt(
        const RuntimeValue& value,
        const STR& functionName,
        const STR& argumentName
    )
    {
        if (!value.isINT())
        {
            throw std::runtime_error(
                STR(functionName) + ": '" + argumentName +
                "' must be an int."
            );
        }

        return value.getINT();
    }

    STR requireString(
        const RuntimeValue& value,
        const STR& functionName,
        const STR& argumentName
    )
    {
        if (!value.isSTRING())
        {
            throw std::runtime_error(
                STR(functionName) + ": '" + argumentName +
                "' must be a string."
            );
        }

        return value.getSTRING();
    }

    std::pair<INT, INT> readInterval(
        const RuntimeValue& value,
        const STR& functionName
    )
    {
        if (!value.isVEC() || value.getVEC() == nullptr)
        {
            throw std::runtime_error(
                functionName + ": interval must be a vector [from, until]."
            );
        }

        const RuntimeValue_Vector* interval = value.getVEC();

        if (interval->size() != 2)
        {
            throw std::runtime_error(
                functionName + ": interval must contain exactly two positions."
            );
        }

        const RuntimeValue& fromValue = interval->at(0);
        const RuntimeValue& untilValue = interval->at(1);

        if (!fromValue.isINT() || !untilValue.isINT())
        {
            throw std::runtime_error(
                functionName + ": interval positions must be integers."
            );
        }

        return {
            fromValue.getINT(),
            untilValue.getINT()
        };
    }

    RuntimeValue convertScalar(
        const RuntimeValue& source,
        array::ElementType target
    )
    {
        if (target == array::ElementType::INT_TYPE)
        {
            if (source.isINT())
                return makeInt(source.getINT());

            if (source.isBOOL())
                return makeInt(source.getBOOL() ? 1 : 0);

            if (source.isFLT())
            {
                const FLT value = source.getFLT();

                if (!std::isfinite(value) || std::trunc(value) != value ||
                    value < -9223372036854775808.0 ||
                    value >= 9223372036854775808.0)
                {
                    throw std::runtime_error(
                        "Cannot convert float to int without losing information."
                    );
                }

                return makeInt(static_cast<INT>(value));
            }

            if (source.isSTRING())
            {
                const STR& text = source.getSTRING();
                std::size_t parsed = 0;
                long long value = 0;

                try
                {
                    value = std::stoll(text, &parsed, 10);
                }
                catch (const std::exception&)
                {
                    throw std::runtime_error(
                        "Cannot convert string '" + text + "' to int."
                    );
                }

                if (parsed != text.size())
                {
                    throw std::runtime_error(
                        "Cannot convert string '" + text + "' to int."
                    );
                }

                return makeInt(static_cast<INT>(value));
            }
        }

        if (target == array::ElementType::FLOAT_TYPE)
        {
            if (source.isFLT())
                return makeFloat(source.getFLT());

            if (source.isINT())
                return makeFloat(static_cast<FLT>(source.getINT()));

            if (source.isBOOL())
                return makeFloat(source.getBOOL() ? 1.0 : 0.0);

            if (source.isSTRING())
            {
                const STR& text = source.getSTRING();
                std::size_t parsed = 0;
                FLT value = 0.0;

                try
                {
                    value = std::stod(text, &parsed);
                }
                catch (const std::exception&)
                {
                    throw std::runtime_error(
                        "Cannot convert string '" + text + "' to float."
                    );
                }

                if (parsed != text.size())
                {
                    throw std::runtime_error(
                        "Cannot convert string '" + text + "' to float."
                    );
                }

                return makeFloat(value);
            }
        }

        if (target == array::ElementType::BOOL_TYPE)
        {
            if (source.isBOOL())
                return makeBool(source.getBOOL());

            if (source.isINT())
                return makeBool(source.getINT() != 0);

            if (source.isFLT())
                return makeBool(source.getFLT() != 0.0);

            if (source.isSTRING())
            {
                const STR& text = source.getSTRING();

                if (text == "true" || text == "1")
                    return makeBool(true);

                if (text == "false" || text == "0")
                    return makeBool(false);

                throw std::runtime_error(
                    "Cannot convert string '" + text + "' to bool."
                );
            }
        }

        if (target == array::ElementType::STRING_TYPE)
        {
            if (source.isSTRING())
                return makeString(source.getSTRING());

            if (source.isINT())
                return makeString(std::to_string(source.getINT()));

            if (source.isFLT())
                return makeString(std::to_string(source.getFLT()));

            if (source.isBOOL())
                return makeString(source.getBOOL() ? "true" : "false");
        }

        throw std::runtime_error(
            "Conversion between these Array element types is not supported."
        );
    }

    BOOL scalarLess(
        const RuntimeValue& left,
        const RuntimeValue& right
    )
    {
        if (left.isINT() && right.isINT())
            return left.getINT() < right.getINT();

        if (left.isFLT() && right.isFLT())
        {
            const FLT lhs = left.getFLT();
            const FLT rhs = right.getFLT();
            const BOOL lhsNaN = std::isnan(lhs);
            const BOOL rhsNaN = std::isnan(rhs);

            if (lhsNaN)
                return false;

            if (rhsNaN)
                return true;

            return lhs < rhs;
        }

        if (left.isSTRING() && right.isSTRING())
            return left.getSTRING() < right.getSTRING();

        throw std::runtime_error(
            "Vector sort requires vectors with matching int, float or string elements."
        );
    }

    enum class VectorSortType
    {
        INT_TYPE,
        FLOAT_TYPE,
        STRING_TYPE
    };

    VectorSortType vectorScalarType(
        const RuntimeValue& value
    )
    {
        if (value.isINT())
            return VectorSortType::INT_TYPE;

        if (value.isFLT())
            return VectorSortType::FLOAT_TYPE;

        if (value.isSTRING())
            return VectorSortType::STRING_TYPE;

        throw std::runtime_error(
            "Vector sort supports only int, float and string elements."
        );
    }

    BOOL vectorLexicographicalLess(
        const RuntimeValue_Vector& left,
        const RuntimeValue_Vector& right
    )
    {
        const std::size_t commonSize =
            std::min(left.size(), right.size());

        for (std::size_t i = 0; i < commonSize; ++i)
        {
            const RuntimeValue& lhs = left.at(static_cast<INT>(i));
            const RuntimeValue& rhs = right.at(static_cast<INT>(i));

            if (scalarLess(lhs, rhs))
                return true;

            if (scalarLess(rhs, lhs))
                return false;
        }

        return left.size() < right.size();
    }

    // Constante operations still use BuiltinMutFunc internally so the
    // interpreter passes the receiver by reference instead of cloning the
    // complete RuntimeValue (and every nested object) for each read.
    RuntimeValue getTypeReference(std::vector<RuntimeValue*>& args)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.getType() expects no arguments.");

        return makeString(
            requireArray(
                requireArgument(args, 0, "Array.getType()"),
                "Array.getType()"
            )->getType()
        );
    }

    RuntimeValue sizeReference(std::vector<RuntimeValue*>& args)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.size() expects no arguments.");

        return makeInt(static_cast<INT>(
            requireArray(
                requireArgument(args, 0, "Array.size()"),
                "Array.size()"
            )->size()
        ));
    }

    RuntimeValue emptyReference(std::vector<RuntimeValue*>& args)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.empty() expects no arguments.");

        return makeBool(
            requireArray(
                requireArgument(args, 0, "Array.empty()"),
                "Array.empty()"
            )->empty()
        );
    }

    RuntimeValue getReference(std::vector<RuntimeValue*>& args)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.get() expects one position.");

        array::Array* object = requireArray(
            requireArgument(args, 0, "Array.get()"),
            "Array.get()"
        );
        const INT position = requireInt(
            requireArgument(args, 1, "Array.get()"),
            "Array.get()",
            "position"
        );

        return object->get(position);
    }

    RuntimeValue findReference(std::vector<RuntimeValue*>& args)
    {
        if (args.size() < 2 || args.size() > 4)
        {
            throw std::runtime_error(
                "Array.find() expects a value and optional search range."
            );
        }

        array::Array* object = requireArray(
            requireArgument(args, 0, "Array.find()"),
            "Array.find()"
        );
        RuntimeValue& value =
            requireArgument(args, 1, "Array.find()");
        INT from = 0;
        INT until = array::Array::END;

        if (args.size() == 3)
        {
            RuntimeValue& option =
                requireArgument(args, 2, "Array.find()");

            if (option.isVEC())
            {
                const auto range = readInterval(option, "Array.find()");
                from = range.first;
                until = range.second;
            }
            else
            {
                from = requireInt(
                    option,
                    "Array.find()",
                    "from_position"
                );
            }
        }
        else if (args.size() == 4)
        {
            from = requireInt(
                requireArgument(args, 2, "Array.find()"),
                "Array.find()",
                "from_position"
            );
            until = requireInt(
                requireArgument(args, 3, "Array.find()"),
                "Array.find()",
                "until_position"
            );
        }

        return makeInt(object->find(value, from, until));
    }

    RuntimeValue countReference(std::vector<RuntimeValue*>& args)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.count() expects one value.");

        array::Array* object = requireArray(
            requireArgument(args, 0, "Array.count()"),
            "Array.count()"
        );
        RuntimeValue& value =
            requireArgument(args, 1, "Array.count()");

        return makeInt(static_cast<INT>(object->count(value)));
    }

    class ArrayLibraryInitializer final
        : public LibraryInitializer,
          public RuntimeObjectTypeInitializer
    {
    public:
        explicit ArrayLibraryInitializer(
            RuntimeObjectManager& manager
        )
            : RuntimeObjectTypeInitializer(
                manager,
                array::RUNTIME_TYPE_NAME
            )
        {
            RuntimeObjectType* type = getType();

            if (type == nullptr)
            {
                throw std::runtime_error(
                    "Failed to register NativeArray runtime type."
                );
            }

            type->registerMethod(
                "getType",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(getTypeReference)
                }
            );
            type->registerMethod(
                "size",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(sizeReference)
                }
            );
            type->registerMethod(
                "empty",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(emptyReference)
                }
            );
            type->registerMethod(
                "get",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(getReference)
                }
            );
            type->registerMethod(
                "find",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(findReference)
                }
            );
            type->registerMethod(
                "count",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(countReference)
                }
            );
            type->registerMethod(
                "modify",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::modify)
                }
            );
            type->registerMethod(
                "replace",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::replace)
                }
            );
            type->registerMethod(
                "convertto",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::convertto)
                }
            );
            type->registerMethod(
                "append",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::append)
                }
            );
            type->registerMethod(
                "add",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::add)
                }
            );
            type->registerMethod(
                "extend",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::extend)
                }
            );
            type->registerMethod(
                "remove",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::remove)
                }
            );
            type->registerMethod(
                "pop",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::pop)
                }
            );
            type->registerMethod(
                "clear",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::clear)
                }
            );
            type->registerMethod(
                "sort",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::sort)
                }
            );
        }
    };
}

namespace array
{
    bool isARRAY(const RuntimeValue& value) noexcept
    {
        return value.isObject() &&
            nativeArrayFromObject(value.getObject()) != nullptr;
    }

    Array* getARRAY(RuntimeValue& value) noexcept
    {
        if (!value.isObject())
            return nullptr;

        return nativeArrayFromObject(value.getObject());
    }

    const Array* getARRAY(const RuntimeValue& value) noexcept
    {
        if (!value.isObject())
            return nullptr;

        return nativeArrayFromObject(value.getObject());
    }

    Array::Array(
        RuntimeObjectManager* manager,
        RuntimeObjectTypeID typeID,
        ElementType elementType
    )
        : RuntimeObject(manager, typeID),
          data(VEC<INT>{}),
          elementType(elementType)
    {
        switch (elementType)
        {
            case ElementType::INT_TYPE:
                data.emplace<VEC<INT>>();
                break;

            case ElementType::FLOAT_TYPE:
                data.emplace<VEC<FLT>>();
                break;

            case ElementType::BOOL_TYPE:
                data.emplace<VEC<BOOL>>();
                break;

            case ElementType::STRING_TYPE:
                data.emplace<VEC<STR>>();
                break;

            case ElementType::VECTOR_TYPE:
                data.emplace<VEC<std::unique_ptr<RuntimeValue_Vector>>>();
                break;

            case ElementType::ARRAY_TYPE:
                data.emplace<VEC<ArrayElement>>();
                break;

            case ElementType::OBJECT_TYPE:
                data.emplace<VEC<std::unique_ptr<RuntimeObject>>>();
                break;
        }
    }

    Array::~Array() = default;

    std::unique_ptr<RuntimeObject> Array::clone() const
    {
        RuntimeObjectManager* manager = getObjectManager();
        std::unique_ptr<Array> copy;

        if (manager != nullptr)
        {
            copy = manager->createObject<Array>(
                getTypeID(),
                elementType
            );
        }
        else
        {
            copy = std::make_unique<Array>(
                nullptr,
                getTypeID(),
                elementType
            );
        }

        switch (elementType)
        {
            case ElementType::INT_TYPE:
                *copy->getStorage<VEC<INT>>() =
                    *getStorage<VEC<INT>>();
                break;

            case ElementType::FLOAT_TYPE:
                *copy->getStorage<VEC<FLT>>() =
                    *getStorage<VEC<FLT>>();
                break;

            case ElementType::BOOL_TYPE:
                *copy->getStorage<VEC<BOOL>>() =
                    *getStorage<VEC<BOOL>>();
                break;

            case ElementType::STRING_TYPE:
                *copy->getStorage<VEC<STR>>() =
                    *getStorage<VEC<STR>>();
                break;

            case ElementType::VECTOR_TYPE:
            {
                const auto* source =
                    getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>();
                auto* destination =
                    copy->getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>();

                destination->reserve(source->size());

                for (const auto& value : *source)
                {
                    if (value == nullptr)
                    {
                        destination->push_back(nullptr);
                    }
                    else
                    {
                        destination->push_back(
                            std::make_unique<RuntimeValue_Vector>(*value)
                        );
                    }
                }

                break;
            }

            case ElementType::ARRAY_TYPE:
            {
                const auto* source = getStorage<VEC<ArrayElement>>();
                auto* destination = copy->getStorage<VEC<ArrayElement>>();

                destination->reserve(source->size());

                for (const auto& value : *source)
                {
                    destination->push_back({
                        value.object == nullptr
                            ? nullptr
                            : value.object->clone()
                    });
                }

                break;
            }

            case ElementType::OBJECT_TYPE:
            {
                const auto* source =
                    getStorage<VEC<std::unique_ptr<RuntimeObject>>>();
                auto* destination =
                    copy->getStorage<VEC<std::unique_ptr<RuntimeObject>>>();

                destination->reserve(source->size());

                for (const auto& value : *source)
                {
                    destination->push_back(
                        value == nullptr ? nullptr : value->clone()
                    );
                }

                break;
            }
        }

        return copy;
    }

    STR Array::getType() const noexcept
    {
        return elementTypeName(elementType);
    }

    ElementType Array::getElementType() const noexcept
    {
        return elementType;
    }

    STR Array::getDescription() const
    {
        return "Array<" + getType() + ">";
    }

    ElementType Array::parseElementType(const STR& type)
    {
        if (type == "int")
            return ElementType::INT_TYPE;

        if (type == "float")
            return ElementType::FLOAT_TYPE;

        if (type == "bool")
            return ElementType::BOOL_TYPE;

        if (type == "string")
            return ElementType::STRING_TYPE;

        if (type == "vector")
            return ElementType::VECTOR_TYPE;

        if (type == "array")
            return ElementType::ARRAY_TYPE;

        if (type == "object")
            return ElementType::OBJECT_TYPE;

        throw std::runtime_error(
            "Unknown Array element type '" + type + "'."
        );
    }

    STR Array::elementTypeName(ElementType type)
    {
        switch (type)
        {
            case ElementType::INT_TYPE: return "int";
            case ElementType::FLOAT_TYPE: return "float";
            case ElementType::BOOL_TYPE: return "bool";
            case ElementType::STRING_TYPE: return "string";
            case ElementType::VECTOR_TYPE: return "vector";
            case ElementType::ARRAY_TYPE: return "array";
            case ElementType::OBJECT_TYPE: return "object";
        }

        return "unknown";
    }

    void Array::convertToType(const STR& type)
    {
        const ElementType target = parseElementType(type);

        if (target == elementType)
            return;

        const BOOL targetIsScalar =
            target == ElementType::INT_TYPE ||
            target == ElementType::FLOAT_TYPE ||
            target == ElementType::BOOL_TYPE ||
            target == ElementType::STRING_TYPE;

        const BOOL sourceIsScalar =
            elementType == ElementType::INT_TYPE ||
            elementType == ElementType::FLOAT_TYPE ||
            elementType == ElementType::BOOL_TYPE ||
            elementType == ElementType::STRING_TYPE;

        if (!targetIsScalar || !sourceIsScalar)
        {
            throw std::runtime_error(
                "Conversion between composite Array types is not supported."
            );
        }

        Array converted(
            nullptr,
            getTypeID(),
            target
        );

        converted.reserve(size());

        for (std::size_t i = 0; i < size(); ++i)
        {
            RuntimeValue current = get(static_cast<INT>(i));
            RuntimeValue value = convertScalar(current, target);
            converted.append(std::move(value));
        }

        data = std::move(converted.data);
        elementType = target;
    }

    std::size_t Array::size() const noexcept
    {
        return std::visit(
            [](const auto& values) -> std::size_t
            {
                return values.size();
            },
            data
        );
    }

    bool Array::empty() const noexcept
    {
        return size() == 0;
    }

    void Array::reserve(std::size_t capacity)
    {
        std::visit(
            [capacity](auto& values)
            {
                values.reserve(capacity);
            },
            data
        );
    }

    void Array::clear() noexcept
    {
        std::visit(
            [](auto& values)
            {
                values.clear();
            },
            data
        );
    }

    std::size_t Array::normalizeIndex(INT position) const
    {
        if (size() > static_cast<std::size_t>(
                std::numeric_limits<INT>::max()))
        {
            throw std::runtime_error(
                "Array is too large for signed Noki indices."
            );
        }

        const INT length = static_cast<INT>(size());

        if (position < 0)
        {
            if (position < -length)
            {
                throw std::out_of_range(
                    "Array index is out of range."
                );
            }

            position += length;
        }

        if (position < 0 || position >= length)
        {
            throw std::out_of_range(
                "Array index is out of range."
            );
        }

        return static_cast<std::size_t>(position);
    }

    std::size_t Array::normalizeInsertPosition(INT position) const
    {
        if (size() > static_cast<std::size_t>(
                std::numeric_limits<INT>::max()))
        {
            throw std::runtime_error(
                "Array is too large for signed Noki indices."
            );
        }

        const INT length = static_cast<INT>(size());

        if (position < 0)
        {
            if (position < -length - 1)
            {
                throw std::out_of_range(
                    "Array insertion position is out of range."
                );
            }

            position = length + position + 1;
        }

        if (position < 0 || position > length)
        {
            throw std::out_of_range(
                "Array insertion position is out of range."
            );
        }

        return static_cast<std::size_t>(position);
    }

    std::pair<std::size_t, std::size_t> Array::normalizeRange(
        INT from,
        INT until
    ) const
    {
        if (size() > static_cast<std::size_t>(
                std::numeric_limits<INT>::max()))
        {
            throw std::runtime_error(
                "Array is too large for signed Noki indices."
            );
        }

        const INT length = static_cast<INT>(size());

        if (from < 0)
            from += length;

        if (until == END)
            until = length;
        else if (until < 0)
            until += length;

        if (from < 0 || from > length ||
            until < 0 || until > length || from > until)
        {
            throw std::out_of_range(
                "Array range is out of bounds."
            );
        }

        return {
            static_cast<std::size_t>(from),
            static_cast<std::size_t>(until)
        };
    }

    RuntimeValue Array::get(INT position) const
    {
        const std::size_t index = normalizeIndex(position);

        switch (elementType)
        {
            case ElementType::INT_TYPE:
                return makeInt(
                    (*getStorage<VEC<INT>>())[index]
                );

            case ElementType::FLOAT_TYPE:
                return makeFloat(
                    (*getStorage<VEC<FLT>>())[index]
                );

            case ElementType::BOOL_TYPE:
                return makeBool(
                    (*getStorage<VEC<BOOL>>())[index]
                );

            case ElementType::STRING_TYPE:
                return makeString(
                    (*getStorage<VEC<STR>>())[index]
                );

            case ElementType::VECTOR_TYPE:
            {
                const auto& value =
                    (*getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>())[index];

                std::unique_ptr<RuntimeValue_Vector> copy;

                if (value != nullptr)
                {
                    copy = std::make_unique<RuntimeValue_Vector>(*value);
                }

                return RuntimeValue(
                    RTValue{std::move(copy)}
                );
            }

            case ElementType::ARRAY_TYPE:
            {
                const auto& value =
                    (*getStorage<VEC<ArrayElement>>())[index].object;

                if (value == nullptr)
                    return RuntimeValue::fromObject(nullptr);

                return RuntimeValue::fromObject(value->clone());
            }

            case ElementType::OBJECT_TYPE:
            {
                const auto& value =
                    (*getStorage<VEC<std::unique_ptr<RuntimeObject>>>())[index];

                if (value == nullptr)
                    return RuntimeValue::fromObject(nullptr);

                return RuntimeValue::fromObject(value->clone());
            }
        }

        return RuntimeValue(nullptr);
    }

    RuntimeValue Array::pop(INT position)
    {
        const std::size_t index = normalizeIndex(position);

        switch (elementType)
        {
            case ElementType::INT_TYPE:
            {
                auto& values = *getStorage<VEC<INT>>();
                RuntimeValue result = makeInt(values[index]);
                values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                return result;
            }

            case ElementType::FLOAT_TYPE:
            {
                auto& values = *getStorage<VEC<FLT>>();
                RuntimeValue result = makeFloat(values[index]);
                values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                return result;
            }

            case ElementType::BOOL_TYPE:
            {
                auto& values = *getStorage<VEC<BOOL>>();
                RuntimeValue result = makeBool(values[index]);
                values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                return result;
            }

            case ElementType::STRING_TYPE:
            {
                auto& values = *getStorage<VEC<STR>>();
                RuntimeValue result = makeString(std::move(values[index]));
                values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                return result;
            }

            case ElementType::VECTOR_TYPE:
            {
                auto& values =
                    *getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>();
                std::unique_ptr<RuntimeValue_Vector> result =
                    std::move(values[index]);
                values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                return RuntimeValue(RTValue{std::move(result)});
            }

            case ElementType::ARRAY_TYPE:
            {
                auto& values = *getStorage<VEC<ArrayElement>>();
                std::unique_ptr<RuntimeObject> result =
                    std::move(values[index].object);
                values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                return RuntimeValue::fromObject(std::move(result));
            }

            case ElementType::OBJECT_TYPE:
            {
                auto& values =
                    *getStorage<VEC<std::unique_ptr<RuntimeObject>>>();
                std::unique_ptr<RuntimeObject> result =
                    std::move(values[index]);
                values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                return RuntimeValue::fromObject(std::move(result));
            }
        }

        return RuntimeValue(nullptr);
    }

    RuntimeValue Array::pop(INT from, INT until)
    {
        const auto [first, last] = normalizeRange(from, until);
        auto result = std::make_unique<RuntimeValue_Vector>();
        const std::size_t count = last - first;

        for (std::size_t i = 0; i < count; ++i)
        {
            result->pushback(pop(static_cast<INT>(first)));
        }

        return RuntimeValue(
            RTValue{std::move(result)}
        );
    }

    void Array::modify(INT position, const RuntimeValue& value)
    {
        RuntimeValue copy(value);
        modify(position, std::move(copy));
    }

    void Array::modify(INT position, RuntimeValue&& value)
    {
        const std::size_t index = normalizeIndex(position);

        switch (elementType)
        {
            case ElementType::INT_TYPE:
                if (!value.isINT())
                    throw std::runtime_error("Array<int> requires an int value.");
                (*getStorage<VEC<INT>>())[index] = value.getINT();
                break;

            case ElementType::FLOAT_TYPE:
                if (!value.isFLT())
                    throw std::runtime_error("Array<float> requires a float value.");
                (*getStorage<VEC<FLT>>())[index] = value.getFLT();
                break;

            case ElementType::BOOL_TYPE:
                if (!value.isBOOL())
                    throw std::runtime_error("Array<bool> requires a bool value.");
                (*getStorage<VEC<BOOL>>())[index] = value.getBOOL();
                break;

            case ElementType::STRING_TYPE:
                if (!value.isSTRING())
                    throw std::runtime_error("Array<string> requires a string value.");
                (*getStorage<VEC<STR>>())[index] = std::move(value.getSTRING());
                break;

            case ElementType::VECTOR_TYPE:
            {
                if (!value.isVEC() || value.getVEC() == nullptr)
                    throw std::runtime_error("Array<vector> requires a valid vector value.");

                auto& values =
                    *getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>();
                values[index] = std::move(
                    value.get<std::unique_ptr<RuntimeValue_Vector>>()
                );
                break;
            }

            case ElementType::ARRAY_TYPE:
            {
                if (!value.isObject() || value.getObject() == nullptr)
                {
                    throw std::runtime_error(
                        "Array<array> requires an Array instance."
                    );
                }

                const Array* nested =
                    nativeArrayFromObject(value.getObject());

                if (nested == nullptr)
                {
                    throw std::runtime_error(
                        "Array<array> requires an Array instance."
                    );
                }

                if (nested->containsArray(this))
                {
                    throw std::runtime_error(
                        "Array ownership cannot contain a recursive cycle."
                    );
                }

                auto& values = *getStorage<VEC<ArrayElement>>();
                values[index].object =
                    std::move(value.get<std::unique_ptr<RuntimeObject>>());
                break;
            }

            case ElementType::OBJECT_TYPE:
            {
                if (!value.isObject() || value.getObject() == nullptr)
                    throw std::runtime_error("Array<object> requires a valid object.");

                const Array* nested =
                    nativeArrayFromObject(value.getObject());

                if (nested != nullptr && nested->containsArray(this))
                {
                    throw std::runtime_error(
                        "Array ownership cannot contain a recursive cycle."
                    );
                }

                (*getStorage<VEC<std::unique_ptr<RuntimeObject>>>())[index] =
                    std::move(value.get<std::unique_ptr<RuntimeObject>>());
                break;
            }
        }
    }

    void Array::append(const RuntimeValue& value)
    {
        RuntimeValue copy(value);
        append(std::move(copy));
    }

    void Array::append(RuntimeValue&& value)
    {
        switch (elementType)
        {
            case ElementType::INT_TYPE:
                if (!value.isINT())
                    throw std::runtime_error("Array<int> requires int elements.");
                getStorage<VEC<INT>>()->push_back(value.getINT());
                break;

            case ElementType::FLOAT_TYPE:
                if (!value.isFLT())
                    throw std::runtime_error("Array<float> requires float elements.");
                getStorage<VEC<FLT>>()->push_back(value.getFLT());
                break;

            case ElementType::BOOL_TYPE:
                if (!value.isBOOL())
                    throw std::runtime_error("Array<bool> requires bool elements.");
                getStorage<VEC<BOOL>>()->push_back(value.getBOOL());
                break;

            case ElementType::STRING_TYPE:
                if (!value.isSTRING())
                    throw std::runtime_error("Array<string> requires string elements.");
                getStorage<VEC<STR>>()->push_back(std::move(value.getSTRING()));
                break;

            case ElementType::VECTOR_TYPE:
                if (!value.isVEC() || value.getVEC() == nullptr)
                    throw std::runtime_error("Array<vector> requires valid vector elements.");
                getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>()->push_back(
                    std::move(value.get<std::unique_ptr<RuntimeValue_Vector>>())
                );
                break;

            case ElementType::ARRAY_TYPE:
            {
                if (!value.isObject() || value.getObject() == nullptr)
                {
                    throw std::runtime_error(
                        "Array<array> requires Array elements."
                    );
                }

                const Array* nested =
                    nativeArrayFromObject(value.getObject());

                if (nested == nullptr)
                {
                    throw std::runtime_error(
                        "Array<array> requires Array elements."
                    );
                }

                if (nested->containsArray(this))
                {
                    throw std::runtime_error(
                        "Array ownership cannot contain a recursive cycle."
                    );
                }

                getStorage<VEC<ArrayElement>>()->push_back({
                    std::move(value.get<std::unique_ptr<RuntimeObject>>())
                });
                break;
            }

            case ElementType::OBJECT_TYPE:
            {
                if (!value.isObject() || value.getObject() == nullptr)
                    throw std::runtime_error("Array<object> requires object elements.");

                const Array* nested =
                    nativeArrayFromObject(value.getObject());

                if (nested != nullptr && nested->containsArray(this))
                {
                    throw std::runtime_error(
                        "Array ownership cannot contain a recursive cycle."
                    );
                }

                getStorage<VEC<std::unique_ptr<RuntimeObject>>>()->push_back(
                    std::move(value.get<std::unique_ptr<RuntimeObject>>())
                );
                break;
            }
        }
    }

    void Array::insert(INT position, const RuntimeValue& value)
    {
        RuntimeValue copy(value);
        insert(position, std::move(copy));
    }

    void Array::insert(INT position, RuntimeValue&& value)
    {
        const std::size_t index = normalizeInsertPosition(position);

        switch (elementType)
        {
            case ElementType::INT_TYPE:
                if (!value.isINT())
                    throw std::runtime_error("Array<int> requires int elements.");
                getStorage<VEC<INT>>()->insert(
                    getStorage<VEC<INT>>()->begin() + static_cast<std::ptrdiff_t>(index),
                    value.getINT()
                );
                break;

            case ElementType::FLOAT_TYPE:
                if (!value.isFLT())
                    throw std::runtime_error("Array<float> requires float elements.");
                getStorage<VEC<FLT>>()->insert(
                    getStorage<VEC<FLT>>()->begin() + static_cast<std::ptrdiff_t>(index),
                    value.getFLT()
                );
                break;

            case ElementType::BOOL_TYPE:
                if (!value.isBOOL())
                    throw std::runtime_error("Array<bool> requires bool elements.");
                getStorage<VEC<BOOL>>()->insert(
                    getStorage<VEC<BOOL>>()->begin() + static_cast<std::ptrdiff_t>(index),
                    value.getBOOL()
                );
                break;

            case ElementType::STRING_TYPE:
                if (!value.isSTRING())
                    throw std::runtime_error("Array<string> requires string elements.");
                getStorage<VEC<STR>>()->insert(
                    getStorage<VEC<STR>>()->begin() + static_cast<std::ptrdiff_t>(index),
                    std::move(value.getSTRING())
                );
                break;

            case ElementType::VECTOR_TYPE:
                if (!value.isVEC() || value.getVEC() == nullptr)
                    throw std::runtime_error("Array<vector> requires valid vector elements.");
                getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>()->insert(
                    getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>()->begin() + static_cast<std::ptrdiff_t>(index),
                    std::move(value.get<std::unique_ptr<RuntimeValue_Vector>>())
                );
                break;

            case ElementType::ARRAY_TYPE:
            {
                if (!value.isObject() || value.getObject() == nullptr)
                {
                    throw std::runtime_error(
                        "Array<array> requires Array elements."
                    );
                }

                const Array* nested =
                    nativeArrayFromObject(value.getObject());

                if (nested == nullptr)
                {
                    throw std::runtime_error(
                        "Array<array> requires Array elements."
                    );
                }

                if (nested->containsArray(this))
                {
                    throw std::runtime_error(
                        "Array ownership cannot contain a recursive cycle."
                    );
                }

                auto* values = getStorage<VEC<ArrayElement>>();
                values->insert(
                    values->begin() + static_cast<std::ptrdiff_t>(index),
                    ArrayElement{
                        std::move(value.get<std::unique_ptr<RuntimeObject>>())
                    }
                );
                break;
            }

            case ElementType::OBJECT_TYPE:
            {
                if (!value.isObject() || value.getObject() == nullptr)
                    throw std::runtime_error("Array<object> requires object elements.");

                const Array* nested =
                    nativeArrayFromObject(value.getObject());

                if (nested != nullptr && nested->containsArray(this))
                {
                    throw std::runtime_error(
                        "Array ownership cannot contain a recursive cycle."
                    );
                }

                getStorage<VEC<std::unique_ptr<RuntimeObject>>>()->insert(
                    getStorage<VEC<std::unique_ptr<RuntimeObject>>>()->begin() + static_cast<std::ptrdiff_t>(index),
                    std::move(value.get<std::unique_ptr<RuntimeObject>>())
                );
                break;
            }
        }
    }

    void Array::add(const RuntimeValue& value)
    {
        append(value);
    }

    void Array::add(RuntimeValue&& value)
    {
        append(std::move(value));
    }

    void Array::extend(const Array& source)
    {
        if (elementType != source.elementType)
        {
            throw std::runtime_error(
                "Cannot extend an Array with a different element type."
            );
        }

        const std::size_t sourceSize = source.size();
        reserve(size() + sourceSize);

        for (std::size_t i = 0; i < sourceSize; ++i)
        {
            RuntimeValue value = source.get(static_cast<INT>(i));
            append(std::move(value));
        }
    }

    void Array::extend(const RuntimeValue_Vector& source)
    {
        reserve(size() + source.size());

        for (std::size_t i = 0; i < source.size(); ++i)
        {
            append(source.at(static_cast<INT>(i)));
        }
    }

    BOOL Array::valuesEqual(
        const RuntimeValue& left,
        const RuntimeValue& right
    )
    {
        if ((left.isINT() || left.isFLT()) &&
            (right.isINT() || right.isFLT()))
        {
            if (left.isINT() && right.isINT())
                return left.getINT() == right.getINT();

            if (left.isFLT() && right.isFLT())
                return left.getFLT() == right.getFLT();

            const INT integer = left.isINT()
                ? left.getINT()
                : right.getINT();
            const FLT floating = left.isFLT()
                ? left.getFLT()
                : right.getFLT();

            if (!std::isfinite(floating) || std::trunc(floating) != floating ||
                floating < -9223372036854775808.0 ||
                floating >= 9223372036854775808.0)
            {
                return false;
            }

            return integer == static_cast<INT>(floating);
        }

        if (left.isBOOL() && right.isBOOL())
            return left.getBOOL() == right.getBOOL();

        if (left.isSTRING() && right.isSTRING())
            return left.getSTRING() == right.getSTRING();

        if (left.isVEC() && right.isVEC())
        {
            const RuntimeValue_Vector* lhs = left.getVEC();
            const RuntimeValue_Vector* rhs = right.getVEC();

            if (lhs == nullptr || rhs == nullptr)
                return lhs == rhs;

            if (lhs->size() != rhs->size())
                return false;

            for (std::size_t i = 0; i < lhs->size(); ++i)
            {
                if (!valuesEqual(
                        lhs->at(static_cast<INT>(i)),
                        rhs->at(static_cast<INT>(i))))
                {
                    return false;
                }
            }

            return true;
        }

        if (left.isObject() && right.isObject())
        {
            const RuntimeObject* lhs = left.getObject();
            const RuntimeObject* rhs = right.getObject();

            if (lhs == nullptr || rhs == nullptr)
                return lhs == rhs;

            const Array* leftArray = nativeArrayFromObject(lhs);
            const Array* rightArray = nativeArrayFromObject(rhs);

            if (leftArray != nullptr || rightArray != nullptr)
            {
                return leftArray != nullptr &&
                    rightArray != nullptr &&
                    leftArray->equals(*rightArray);
            }

            return lhs == rhs;
        }

        if (left.is<void*>() && right.is<void*>())
            return left.get<void*>() == right.get<void*>();

        return false;
    }

    BOOL Array::equals(const Array& other) const
    {
        if (elementType != other.elementType || size() != other.size())
            return false;

        for (std::size_t i = 0; i < size(); ++i)
        {
            switch (elementType)
            {
                case ElementType::INT_TYPE:
                    if ((*getStorage<VEC<INT>>())[i] !=
                        (*other.getStorage<VEC<INT>>())[i])
                        return false;
                    break;

                case ElementType::FLOAT_TYPE:
                    if ((*getStorage<VEC<FLT>>())[i] !=
                        (*other.getStorage<VEC<FLT>>())[i])
                        return false;
                    break;

                case ElementType::BOOL_TYPE:
                    if ((*getStorage<VEC<BOOL>>())[i] !=
                        (*other.getStorage<VEC<BOOL>>())[i])
                        return false;
                    break;

                case ElementType::STRING_TYPE:
                    if ((*getStorage<VEC<STR>>())[i] !=
                        (*other.getStorage<VEC<STR>>())[i])
                        return false;
                    break;

                case ElementType::VECTOR_TYPE:
                {
                    const auto& lhs =
                        (*getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>())[i];
                    const auto& rhs =
                        (*other.getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>())[i];

                    if (lhs == nullptr || rhs == nullptr)
                    {
                        if (lhs != rhs)
                            return false;
                        break;
                    }

                    if (lhs->size() != rhs->size())
                        return false;

                    for (std::size_t j = 0; j < lhs->size(); ++j)
                    {
                        if (!valuesEqual(
                                lhs->at(static_cast<INT>(j)),
                                rhs->at(static_cast<INT>(j))))
                        {
                            return false;
                        }
                    }

                    break;
                }

                case ElementType::ARRAY_TYPE:
                {
                    const auto& lhs =
                        (*getStorage<VEC<ArrayElement>>())[i].object;
                    const auto& rhs =
                        (*other.getStorage<VEC<ArrayElement>>())[i].object;

                    if (lhs == nullptr || rhs == nullptr)
                    {
                        if (lhs.get() != rhs.get())
                            return false;
                    }
                    else
                    {
                        const Array* leftArray =
                            nativeArrayFromObject(lhs.get());
                        const Array* rightArray =
                            nativeArrayFromObject(rhs.get());

                        if (leftArray == nullptr || rightArray == nullptr ||
                            !leftArray->equals(*rightArray))
                        {
                            return false;
                        }
                    }

                    break;
                }

                case ElementType::OBJECT_TYPE:
                {
                    const auto& lhs =
                        (*getStorage<VEC<std::unique_ptr<RuntimeObject>>>())[i];
                    const auto& rhs =
                        (*other.getStorage<VEC<std::unique_ptr<RuntimeObject>>>())[i];

                    if (lhs.get() != rhs.get())
                        return false;

                    break;
                }
            }
        }

        return true;
    }

    BOOL Array::containsArray(const Array* candidate) const
    {
        if (candidate == nullptr)
            return false;

        if (this == candidate)
            return true;

        if (elementType == ElementType::ARRAY_TYPE)
        {
            const auto* values = getStorage<VEC<ArrayElement>>();

            for (const ArrayElement& value : *values)
            {
                const Array* nested =
                    nativeArrayFromObject(value.object.get());

                if (nested != nullptr && nested->containsArray(candidate))
                    return true;
            }
        }
        else if (elementType == ElementType::OBJECT_TYPE)
        {
            const auto* values =
                getStorage<VEC<std::unique_ptr<RuntimeObject>>>();

            for (const auto& value : *values)
            {
                const Array* nested =
                    nativeArrayFromObject(value.get());

                if (nested != nullptr && nested->containsArray(candidate))
                    return true;
            }
        }

        return false;
    }

    BOOL Array::elementEquals(
        std::size_t index,
        const RuntimeValue& value
    ) const
    {
        switch (elementType)
        {
            case ElementType::INT_TYPE:
                return valuesEqual(
                    makeInt((*getStorage<VEC<INT>>())[index]),
                    value
                );

            case ElementType::FLOAT_TYPE:
                return valuesEqual(
                    makeFloat((*getStorage<VEC<FLT>>())[index]),
                    value
                );

            case ElementType::BOOL_TYPE:
                return valuesEqual(
                    makeBool((*getStorage<VEC<BOOL>>())[index]),
                    value
                );

            case ElementType::STRING_TYPE:
                return valuesEqual(
                    makeString((*getStorage<VEC<STR>>())[index]),
                    value
                );

            case ElementType::VECTOR_TYPE:
            {
                if (!value.isVEC())
                    return false;

                const auto& stored =
                    (*getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>())[index];
                const RuntimeValue_Vector* candidate = value.getVEC();

                if (stored == nullptr || candidate == nullptr)
                    return stored.get() == candidate;

                if (stored->size() != candidate->size())
                    return false;

                for (std::size_t i = 0; i < stored->size(); ++i)
                {
                    if (!valuesEqual(
                            stored->at(static_cast<INT>(i)),
                            candidate->at(static_cast<INT>(i))))
                    {
                        return false;
                    }
                }

                return true;
            }

            case ElementType::ARRAY_TYPE:
            {
                if (!value.isObject())
                    return false;

                const Array* candidate =
                    nativeArrayFromObject(value.getObject());
                const auto& stored =
                    (*getStorage<VEC<ArrayElement>>())[index].object;

                if (stored == nullptr || candidate == nullptr)
                    return stored.get() == value.getObject();

                const Array* storedArray =
                    nativeArrayFromObject(stored.get());

                return storedArray != nullptr &&
                    storedArray->equals(*candidate);
            }

            case ElementType::OBJECT_TYPE:
            {
                if (!value.isObject())
                    return false;

                const auto& stored =
                    (*getStorage<VEC<std::unique_ptr<RuntimeObject>>>())[index];

                return stored.get() == value.getObject();
            }
        }

        return false;
    }

    INT Array::find(
        const RuntimeValue& value,
        INT from,
        INT until
    ) const
    {
        const auto [first, last] = normalizeRange(from, until);

        for (std::size_t i = first; i < last; ++i)
        {
            if (elementEquals(i, value))
                return static_cast<INT>(i);
        }

        return -1;
    }

    std::size_t Array::count(
        const RuntimeValue& value,
        INT from,
        INT until
    ) const
    {
        const auto [first, last] = normalizeRange(from, until);
        std::size_t occurrences = 0;

        for (std::size_t i = first; i < last; ++i)
        {
            if (elementEquals(i, value))
                ++occurrences;
        }

        return occurrences;
    }

    std::size_t Array::replace(
        const RuntimeValue& oldValue,
        const RuntimeValue& newValue,
        std::size_t maxReplacements,
        INT from,
        INT until
    )
    {
        const auto [first, last] = normalizeRange(from, until);
        std::size_t replacements = 0;

        if (maxReplacements == 0)
            return 0;

        for (std::size_t i = first;
             i < last && replacements < maxReplacements;
             ++i)
        {
            if (elementEquals(i, oldValue))
            {
                modify(static_cast<INT>(i), newValue);
                ++replacements;
            }
        }

        return replacements;
    }

    std::size_t Array::remove(
        const RuntimeValue& value,
        INT from,
        INT until
    )
    {
        const auto [first, last] = normalizeRange(from, until);
        std::size_t removed = 0;
        std::size_t index = first;
        std::size_t end = last;

        switch (elementType)
        {
            case ElementType::INT_TYPE:
            {
                auto& values = *getStorage<VEC<INT>>();
                while (index < end)
                {
                    if (valuesEqual(makeInt(values[index]), value))
                    {
                        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                        --end;
                        ++removed;
                    }
                    else ++index;
                }
                break;
            }

            case ElementType::FLOAT_TYPE:
            {
                auto& values = *getStorage<VEC<FLT>>();
                while (index < end)
                {
                    if (valuesEqual(makeFloat(values[index]), value))
                    {
                        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                        --end;
                        ++removed;
                    }
                    else ++index;
                }
                break;
            }

            case ElementType::BOOL_TYPE:
            {
                auto& values = *getStorage<VEC<BOOL>>();
                while (index < end)
                {
                    if (valuesEqual(makeBool(values[index]), value))
                    {
                        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                        --end;
                        ++removed;
                    }
                    else ++index;
                }
                break;
            }

            case ElementType::STRING_TYPE:
            {
                auto& values = *getStorage<VEC<STR>>();
                while (index < end)
                {
                    if (valuesEqual(makeString(values[index]), value))
                    {
                        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                        --end;
                        ++removed;
                    }
                    else ++index;
                }
                break;
            }

            case ElementType::VECTOR_TYPE:
            {
                auto& values =
                    *getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>();
                while (index < end)
                {
                    RuntimeValue stored(
                        RTValue{
                            values[index] == nullptr
                                ? std::unique_ptr<RuntimeValue_Vector>()
                                : std::make_unique<RuntimeValue_Vector>(*values[index])
                        }
                    );

                    if (valuesEqual(stored, value))
                    {
                        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                        --end;
                        ++removed;
                    }
                    else ++index;
                }
                break;
            }

            case ElementType::ARRAY_TYPE:
            {
                auto& values = *getStorage<VEC<ArrayElement>>();
                while (index < end)
                {
                    BOOL equal = false;

                    if (value.isObject())
                    {
                        const Array* candidate =
                            nativeArrayFromObject(value.getObject());
                        const Array* stored =
                            nativeArrayFromObject(values[index].object.get());

                        if (candidate == nullptr || stored == nullptr)
                        {
                            equal = values[index].object.get() ==
                                value.getObject();
                        }
                        else
                        {
                            equal = stored->equals(*candidate);
                        }
                    }

                    if (equal)
                    {
                        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                        --end;
                        ++removed;
                    }
                    else ++index;
                }
                break;
            }

            case ElementType::OBJECT_TYPE:
            {
                auto& values =
                    *getStorage<VEC<std::unique_ptr<RuntimeObject>>>();
                while (index < end)
                {
                    const RuntimeObject* candidate =
                        value.isObject() ? value.getObject() : nullptr;

                    if (candidate != nullptr && values[index].get() == candidate)
                    {
                        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index));
                        --end;
                        ++removed;
                    }
                    else ++index;
                }
                break;
            }
        }

        return removed;
    }

    void Array::sort()
    {
        switch (elementType)
        {
            case ElementType::INT_TYPE:
            {
                auto& values = *getStorage<VEC<INT>>();
                std::stable_sort(values.begin(), values.end());
                return;
            }

            case ElementType::FLOAT_TYPE:
            {
                auto& values = *getStorage<VEC<FLT>>();

                std::stable_sort(
                    values.begin(),
                    values.end(),
                    [](FLT left, FLT right)
                    {
                        const BOOL leftNaN = std::isnan(left);
                        const BOOL rightNaN = std::isnan(right);

                        if (leftNaN)
                            return false;

                        if (rightNaN)
                            return true;

                        return left < right;
                    }
                );

                return;
            }

            case ElementType::STRING_TYPE:
            {
                auto& values = *getStorage<VEC<STR>>();
                std::stable_sort(values.begin(), values.end());
                return;
            }

            case ElementType::VECTOR_TYPE:
            {
                auto& values =
                    *getStorage<VEC<std::unique_ptr<RuntimeValue_Vector>>>();

                VectorSortType commonType = VectorSortType::INT_TYPE;
                BOOL hasCommonType = false;

                for (const auto& vector : values)
                {
                    if (vector == nullptr)
                    {
                        throw std::runtime_error(
                            "Cannot sort an Array containing a null vector."
                        );
                    }

                    if (vector->size() == 0)
                        continue;

                    VectorSortType vectorType =
                        vectorScalarType(vector->at(0));

                    for (std::size_t j = 1; j < vector->size(); ++j)
                    {
                        if (vectorScalarType(vector->at(static_cast<INT>(j))) != vectorType)
                        {
                            throw std::runtime_error(
                                "Cannot sort vectors containing mixed element types."
                            );
                        }
                    }

                    if (!hasCommonType)
                    {
                        commonType = vectorType;
                        hasCommonType = true;
                    }
                    else if (commonType != vectorType)
                    {
                        throw std::runtime_error(
                            "Cannot sort vectors with different element types."
                        );
                    }
                }

                std::stable_sort(
                    values.begin(),
                    values.end(),
                    [](const auto& left, const auto& right)
                    {
                        if (left->size() == 0)
                            return right->size() != 0;

                        if (right->size() == 0)
                            return false;

                        return vectorLexicographicalLess(*left, *right);
                    }
                );

                return;
            }

            case ElementType::BOOL_TYPE:
            case ElementType::ARRAY_TYPE:
            case ElementType::OBJECT_TYPE:
                throw std::runtime_error(
                    "Array.sort() supports int, float, string and vectors of int, float or string."
                );
        }
    }

    std::unique_ptr<LibraryInitializer> createInitializer(
        RuntimeObjectManager& manager
    )
    {
        return std::make_unique<ArrayLibraryInitializer>(manager);
    }

    RuntimeValue create(mutableArgs)
    {
        if (args.empty() || args.size() > 2 || args[0] == nullptr)
        {
            throw std::runtime_error(
                "array.create() expects a type and an optional values vector."
            );
        }

        const STR typeName = requireString(
            *args[0],
            "array.create()",
            "type"
        );

        const ElementType type = Array::parseElementType(typeName);
        RuntimeObjectType* runtimeType =
            runtime.objects.findType(RUNTIME_TYPE_NAME);

        if (runtimeType == nullptr)
        {
            throw std::runtime_error(
                "array.create(): NativeArray runtime type is not initialized."
            );
        }

        auto object = runtime.objects.createObject<Array>(
            runtimeType->getID(),
            type
        );

        if (args.size() == 1)
            return RuntimeValue::fromObject(std::move(object));

        if (args[1] == nullptr || !args[1]->isVEC() || args[1]->getVEC() == nullptr)
        {
            throw std::runtime_error(
                "array.create(): initial values must be a valid Noki vector."
            );
        }

        RuntimeValue_Vector* values = args[1]->getVEC();

        // Validate the complete input before transferring any ownership.
        for (std::size_t i = 0; i < values->size(); ++i)
        {
            const RuntimeValue& value = values->at(static_cast<INT>(i));
            BOOL valid = false;

            switch (type)
            {
                case ElementType::INT_TYPE:
                    valid = value.isINT();
                    break;

                case ElementType::FLOAT_TYPE:
                    valid = value.isFLT();
                    break;

                case ElementType::BOOL_TYPE:
                    valid = value.isBOOL();
                    break;

                case ElementType::STRING_TYPE:
                    valid = value.isSTRING();
                    break;

                case ElementType::VECTOR_TYPE:
                    valid = value.isVEC() && value.getVEC() != nullptr;
                    break;

                case ElementType::ARRAY_TYPE:
                    valid = value.isObject() &&
                        nativeArrayFromObject(value.getObject()) != nullptr;
                    break;

                case ElementType::OBJECT_TYPE:
                    valid = value.isObject() && value.getObject() != nullptr;
                    break;
            }

            if (!valid)
            {
                throw std::runtime_error(
                    "array.create(): initial value at position " +
                    std::to_string(i) +
                    " is incompatible with Array<" + typeName + ">."
                );
            }
        }

        object->reserve(values->size());

        for (std::size_t i = 0; i < values->size(); ++i)
        {
            RuntimeValue& value = values->at(static_cast<INT>(i));

            if (type == ElementType::VECTOR_TYPE ||
                type == ElementType::ARRAY_TYPE ||
                type == ElementType::OBJECT_TYPE)
            {
                object->append(std::move(value));
            }
            else
            {
                object->append(value);
            }
        }

        return RuntimeValue::fromObject(std::move(object));
    }

    RuntimeValue getType(fixedArgs)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.getType() expects no arguments.");

        return makeString(requireArray(args[0], "Array.getType()")->getType());
    }

    RuntimeValue size(fixedArgs)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.size() expects no arguments.");

        return makeInt(static_cast<INT>(
            requireArray(args[0], "Array.size()")->size()
        ));
    }

    RuntimeValue empty(fixedArgs)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.empty() expects no arguments.");

        return makeBool(requireArray(args[0], "Array.empty()")->empty());
    }

    RuntimeValue get(fixedArgs)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.get() expects one position.");

        const Array* object = requireArray(args[0], "Array.get()");
        const INT position = requireInt(args[1], "Array.get()", "position");

        return object->get(position);
    }

    RuntimeValue find(fixedArgs)
    {
        if (args.size() < 2 || args.size() > 4)
        {
            throw std::runtime_error(
                "Array.find() expects a value and optional search range."
            );
        }

        const Array* object = requireArray(args[0], "Array.find()");
        INT from = 0;
        INT until = Array::END;

        if (args.size() == 3)
        {
            if (args[2].isVEC())
            {
                const auto range = readInterval(args[2], "Array.find()");
                from = range.first;
                until = range.second;
            }
            else
            {
                from = requireInt(args[2], "Array.find()", "from_position");
            }
        }
        else if (args.size() == 4)
        {
            from = requireInt(args[2], "Array.find()", "from_position");
            until = requireInt(args[3], "Array.find()", "until_position");
        }

        return makeInt(object->find(args[1], from, until));
    }

    RuntimeValue count(fixedArgs)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.count() expects one value.");

        const Array* object = requireArray(args[0], "Array.count()");

        return makeInt(static_cast<INT>(object->count(args[1])));
    }

    RuntimeValue modify(mutableArgs)
    {
        if (args.size() != 3)
            throw std::runtime_error("Array.modify() expects position and value.");

        Array* object = requireArray(
            requireArgument(args, 0, "Array.modify()"),
            "Array.modify()"
        );

        const INT position = requireInt(
            requireArgument(args, 1, "Array.modify()"),
            "Array.modify()",
            "position"
        );

        object->modify(
            position,
            requireArgument(args, 2, "Array.modify()")
        );

        return RuntimeValue(nullptr);
    }

    RuntimeValue replace(mutableArgs)
    {
        if (args.size() < 3 || args.size() > 5)
        {
            throw std::runtime_error(
                "Array.replace() expects old value, new value and optional limit/range."
            );
        }

        Array* object = requireArray(
            requireArgument(args, 0, "Array.replace()"),
            "Array.replace()"
        );

        std::size_t limit = std::numeric_limits<std::size_t>::max();
        INT from = 0;
        INT until = Array::END;

        if (args.size() == 4)
        {
            RuntimeValue& option = requireArgument(args, 3, "Array.replace()");

            if (option.isVEC())
            {
                const auto range = readInterval(option, "Array.replace()");
                from = range.first;
                until = range.second;
            }
            else
            {
                const INT times = requireInt(
                    option,
                    "Array.replace()",
                    "times"
                );

                if (times < 0)
                {
                    throw std::runtime_error(
                        "Array.replace(): times cannot be negative."
                    );
                }

                limit = static_cast<std::size_t>(times);
            }
        }
        else if (args.size() == 5)
        {
            from = requireInt(
                requireArgument(args, 3, "Array.replace()"),
                "Array.replace()",
                "first_position"
            );
            until = requireInt(
                requireArgument(args, 4, "Array.replace()"),
                "Array.replace()",
                "until_position"
            );
        }

        RuntimeValue* oldValue = args[1];
        RuntimeValue* newValue = args[2];

        const std::size_t replaced = object->replace(
            *oldValue,
            *newValue,
            limit,
            from,
            until
        );

        return makeInt(static_cast<INT>(replaced));
    }

    RuntimeValue convertto(mutableArgs)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.convertto() expects a type name.");

        Array* object = requireArray(
            requireArgument(args, 0, "Array.convertto()"),
            "Array.convertto()"
        );

        object->convertToType(
            requireString(
                requireArgument(args, 1, "Array.convertto()"),
                "Array.convertto()",
                "new_type"
            )
        );

        return RuntimeValue(nullptr);
    }

    RuntimeValue append(mutableArgs)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.append() expects one value.");

        Array* object = requireArray(
            requireArgument(args, 0, "Array.append()"),
            "Array.append()"
        );

        object->append(
            requireArgument(args, 1, "Array.append()")
        );

        return RuntimeValue(nullptr);
    }

    RuntimeValue add(mutableArgs)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.add() expects one value.");

        Array* object = requireArray(
            requireArgument(args, 0, "Array.add()"),
            "Array.add()"
        );

        object->add(
            requireArgument(args, 1, "Array.add()")
        );

        return RuntimeValue(nullptr);
    }

    RuntimeValue extend(mutableArgs)
    {
        if (args.size() != 2)
            throw std::runtime_error("Array.extend() expects one Array or vector.");

        Array* object = requireArray(
            requireArgument(args, 0, "Array.extend()"),
            "Array.extend()"
        );

        RuntimeValue& source =
            requireArgument(args, 1, "Array.extend()");

        if (source.isVector())
        {
            const RuntimeValue_Vector* values = source.getVEC();

            if (values == nullptr)
                throw std::runtime_error("Array.extend() received a null vector.");

            object->extend(*values);
        }
        else if (source.isObject())
        {
            const Array* other = nativeArrayFromObject(source.getObject());

            if (other == nullptr)
            {
                throw std::runtime_error(
                    "Array.extend() expects another Array or a vector."
                );
            }

            object->extend(*other);
        }
        else
        {
            throw std::runtime_error(
                "Array.extend() expects another Array or a vector."
            );
        }

        return RuntimeValue(nullptr);
    }

    RuntimeValue remove(mutableArgs)
    {
        if (args.size() != 3 && args.size() != 4)
        {
            throw std::runtime_error(
                "Array.remove() expects a value and an interval, or a value and two positions."
            );
        }

        Array* object = requireArray(
            requireArgument(args, 0, "Array.remove()"),
            "Array.remove()"
        );

        INT from = 0;
        INT until = Array::END;
        RuntimeValue* value = args[1];

        if (args.size() == 3)
        {
            const auto range = readInterval(
                requireArgument(args, 2, "Array.remove()"),
                "Array.remove()"
            );
            from = range.first;
            until = range.second;
        }
        else
        {
            from = requireInt(
                requireArgument(args, 2, "Array.remove()"),
                "Array.remove()",
                "from_position"
            );
            until = requireInt(
                requireArgument(args, 3, "Array.remove()"),
                "Array.remove()",
                "until_position"
            );
        }

        return makeInt(static_cast<INT>(object->remove(*value, from, until)));
    }

    RuntimeValue pop(mutableArgs)
    {
        if (args.size() != 2 && args.size() != 3)
        {
            throw std::runtime_error(
                "Array.pop() expects one position or a from/until pair."
            );
        }

        Array* object = requireArray(
            requireArgument(args, 0, "Array.pop()"),
            "Array.pop()"
        );

        if (args.size() == 2)
        {
            const INT position = requireInt(
                requireArgument(args, 1, "Array.pop()"),
                "Array.pop()",
                "position"
            );

            return object->pop(position);
        }

        const INT from = requireInt(
            requireArgument(args, 1, "Array.pop()"),
            "Array.pop()",
            "from_position"
        );
        const INT until = requireInt(
            requireArgument(args, 2, "Array.pop()"),
            "Array.pop()",
            "until_position"
        );

        return object->pop(from, until);
    }

    RuntimeValue clear(mutableArgs)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.clear() expects no arguments.");

        requireArray(
            requireArgument(args, 0, "Array.clear()"),
            "Array.clear()"
        )->clear();

        return RuntimeValue(nullptr);
    }

    RuntimeValue sort(mutableArgs)
    {
        if (args.size() != 1)
            throw std::runtime_error("Array.sort() expects no arguments.");

        requireArray(
            requireArgument(args, 0, "Array.sort()"),
            "Array.sort()"
        )->sort();

        return RuntimeValue(nullptr);
    }
}

Library create_array_Library()
{
    return Library
    {
        array::LIBRARY_NAME,
        {
            {
                "create",
                BuiltinEntry{
                    static_cast<BuiltinMutFunc>(array::create)
                }
            }
        },
        {},
        array::createInitializer
    };
}
