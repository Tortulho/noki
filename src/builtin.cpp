#include "runtimeval.hpp"
#include <vector>
#include "builtin.hpp"
#include "builtinEntry.hpp"   
#include <string>
#include <iostream>
#include <charconv>
#include <limits>
#include <stdexcept>
#include "runtime.hpp"
#include "runtimevalRange.hpp"
#include "runtimeobjectReference.hpp"

#define argc args.size()

RuntimeValue builtin::println(const std::vector<RuntimeValue>& args) {

    for (size_t idx = 0; idx < args.size(); idx++) {
        args[idx].print();
    }
    std::cout << '\n';
    return RuntimeValue(nullptr);
}

RuntimeValue builtin::print(const std::vector<RuntimeValue>& args) {

    for (size_t idx = 0; idx < args.size(); idx++) {
        args[idx].print();
    }
    return RuntimeValue(nullptr);
}

RuntimeValue builtin::toInt(const std::vector<RuntimeValue>& args) {

    if (argc != 1) return RuntimeValue(nullptr);
    
    if (args[0].is<int64_t>()) return RuntimeValue(args[0].get<int64_t>());

    if (args[0].is<double>()) {
        double val = args[0].get<double>();
        int64_t rtval;
        if (val > INT64_MAX) {
            rtval = INT64_MAX;
            fprintf(stderr,"Value to big to convert %.2lf, using %ld.\n",val,rtval);
        } else if (val < INT64_MIN) {
            rtval = INT64_MIN;
            fprintf(stderr,"Value to big to convert %.2lf, using %ld.\n",val,rtval);
        } else {
            rtval = (int64_t)val;
        }
        return RuntimeValue(int64_t(rtval));
    };

    if (args[0].is<bool>()) {
        bool val = args[0].get<bool>();
        int64_t rtval;
        if (val) rtval = 1;
        else rtval = 0;
        return RuntimeValue(int64_t(rtval));
    };

    if (args[0].is<std::string>()) {
        std::string_view str = args[0].get<std::string>();
        int64_t value;
        auto result = std::from_chars(
            str.data(),
            str.data() + str.size(),
            value
        );

        if (result.ec != std::errc{} || result.ptr != str.data() + str.size()) {
            return RuntimeValue(nullptr);
        }

        return RuntimeValue(value);
    };

    return RuntimeValue(nullptr);

}

RuntimeValue builtin::toFloat(const std::vector<RuntimeValue>& args) {

    if (argc != 1) return RuntimeValue(nullptr);
    
    if (args[0].is<double>()) return RuntimeValue(args[0].get<double>());

    if (args[0].is<int64_t>()) {
        double rtval = args[0].get<int64_t>();
        return RuntimeValue(double(rtval));
    };

    if (args[0].is<bool>()) {
        bool val = args[0].get<bool>();
        double rtval;
        if (val) rtval = 1.0;
        else rtval = 0.0;
        return RuntimeValue(double(rtval));
    };

    if (args[0].is<std::string>()) {
        std::string_view str = args[0].get<std::string>();
        double value;
        auto result = std::from_chars(
            str.data(),
            str.data() + str.size(),
            value
        );

        if (result.ec != std::errc{} || result.ptr != str.data() + str.size()) {
            return RuntimeValue(nullptr);
        }

        return RuntimeValue(value);
    };

    return RuntimeValue(nullptr);

}

RuntimeValue builtin::toString(const std::vector<RuntimeValue>& args) {

    if (argc != 1) return RuntimeValue(nullptr);

    const RuntimeValue& value = args[0];

    if (value.is<std::string>()) return value;

    if (value.is<int64_t>())
        return RuntimeValue(std::to_string(value.get<int64_t>()));

    if (value.is<double>())
        return RuntimeValue(std::to_string(value.get<double>()));

    if (value.is<bool>())
        return RuntimeValue(value.get<bool>() ? "true" : "false");

    return RuntimeValue(nullptr);

}

RuntimeValue builtin::range(const std::vector<RuntimeValue>& args)
{
    int64_t start = 0;
    int64_t stop = 0;
    int64_t step = 1;

    if (args.size() == 1)
    {
        if (!args[0].is<int64_t>())
        {
            throw std::runtime_error(
                "range(stop) expects one integer argument."
            );
        }

        stop = args[0].get<int64_t>();
    }
    else if (args.size() == 2 || args.size() == 3)
    {
        if (!args[0].is<int64_t>() || !args[1].is<int64_t>())
        {
            throw std::runtime_error(
                "range(start, stop, step) expects integer arguments."
            );
        }

        start = args[0].get<int64_t>();
        stop = args[1].get<int64_t>();

        if (args.size() == 3)
        {
            if (!args[2].is<int64_t>())
            {
                throw std::runtime_error(
                    "range step must be an integer."
                );
            }

            step = args[2].get<int64_t>();
        }
    }
    else
    {
        throw std::runtime_error(
            "range expects one, two or three integer arguments."
        );
    }

    auto range = runtime.objects.createObject<RuntimeRange>(
        runtime.getRangeTypeID(),
        start,
        stop,
        step
    );

    return RuntimeValue::fromObject(std::move(range));
}



const BuiltinEntry* builtin::findFunction(const std::string& name)
{
    auto it = funcs.find(name);

    if (it == funcs.end()) return nullptr;

    return &it->second;
}

RuntimeValue builtin::getInput(const std::vector<RuntimeValue>& args)
{
    if (!args.empty()) return RuntimeValue(nullptr);
    std::string value;
    std::getline(std::cin, value);
    return RuntimeValue(value);
}

RuntimeValue builtin::type(const std::vector<RuntimeValue>& args) {

    if (argc != 1) return RuntimeValue(nullptr);
    const RuntimeValue& value = args[0];

    if (value.is<std::string>())
        return RuntimeValue("string");

    if (value.is<int64_t>())
        return RuntimeValue("int");

    if (value.is<double>())
        return RuntimeValue("float");

    if (value.is<bool>())
        return RuntimeValue("bool");
    
    if (value.isVector())
        return RuntimeValue("vector");
    
    if (value.isObject())
    {
        const RuntimeObject* object = value.getObject();

        if (object == nullptr)
            return RuntimeValue("null");

        // Object references are transparent for language-level type
        // inspection: type(this) reports the referenced Noki class,
        // not the internal reference-wrapper implementation.
        object = resolveRuntimeObjectReference(object);

        const RuntimeObjectType* objectType =
            runtime.objects.findType(object->getTypeID());

        if (objectType == nullptr)
            return RuntimeValue(nullptr);

        return RuntimeValue(objectType->getName());
    }

    return RuntimeValue("null");
}

RuntimeValue builtin::isInt(const std::vector<RuntimeValue>& args) {
    if (argc != 1) return RuntimeValue(nullptr);
    const RuntimeValue& value = args[0];

    if (value.is<int64_t>())
        return RuntimeValue(true);
    
    return RuntimeValue(false);
}

RuntimeValue builtin::isFloat(const std::vector<RuntimeValue>& args) {
    
    if (argc != 1) return RuntimeValue(nullptr);
    const RuntimeValue& value = args[0];

    if (value.is<double>())
        return RuntimeValue(true);
    
    return RuntimeValue(false);
}

RuntimeValue builtin::isString(const std::vector<RuntimeValue>& args) {
    if (argc != 1) return RuntimeValue(nullptr);
    const RuntimeValue& value = args[0];

    if (value.is<std::string>())
        return RuntimeValue(true);
    
    return RuntimeValue(false);
}

RuntimeValue builtin::isBool(const std::vector<RuntimeValue>& args) {
    if (argc != 1) return RuntimeValue(nullptr);
    const RuntimeValue& value = args[0];

    if (value.is<bool>())
        return RuntimeValue(true);
    
    return RuntimeValue(false);
}

RuntimeValue builtin::isNull(const std::vector<RuntimeValue>& args) {
    if (argc != 1) return RuntimeValue(nullptr);
    const RuntimeValue& value = args[0];

    if (value.is<void*>())
        return RuntimeValue(true);
    
    return RuntimeValue(false);
}

const std::unordered_map<std::string,BuiltinEntry> builtin::funcs =
{
    {"say", {builtin::println}},
    {"println", {builtin::println}},
    {"print", {builtin::print}},
    {"getInput", {builtin::getInput}},
    {"input", {builtin::getInput}},
    {"int", {builtin::toInt}},
    {"float", {builtin::toFloat}},
    {"string", {builtin::toString}},
    {"range", {builtin::range}},
    {"type", {builtin::type}},
    {"isInt", {builtin::isInt}},
    {"isFloat", {builtin::isFloat}},
    {"isBool", {builtin::isBool}},
    {"isString", {builtin::isString}},
    {"isNull", {builtin::isNull}},
};