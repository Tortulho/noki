#include "time.hpp"

#include "libinitializer.hpp"
#include "runtime.hpp"
#include "runtimeobjectManager.hpp"
#include "runtimeobjectTypeInitializer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace nokitime
{
TimeObject::TimeObject(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    INT timestampNs
)
    : RuntimeObject(manager, typeID),
      value(timestampNs)
{
}

INT TimeObject::getValue() const noexcept
{
    return value;
}

void TimeObject::setValue(INT timestampNs) noexcept
{
    value = timestampNs;
}

UnixTimeObject::UnixTimeObject(
    RuntimeObjectManager* manager,
    RuntimeObjectTypeID typeID,
    INT timestampNs
)
    : TimeObject(manager, typeID, timestampNs)
{
}

std::unique_ptr<RuntimeObject> UnixTimeObject::clone() const
{
    RuntimeObjectManager* manager = getObjectManager();

    if (manager == nullptr)
    {
        return std::make_unique<UnixTimeObject>(
            nullptr,
            getTypeID(),
            value
        );
    }

    return manager->createObject<UnixTimeObject>(
        getTypeID(),
        value
    );
}

namespace
{
    constexpr const char* TIME_TYPE_NAME = "time";

    constexpr INT NS_PER_MS = 1'000'000LL;
    constexpr INT NS_PER_SEC = 1'000'000'000LL;
    constexpr INT NS_PER_MIN = 60LL * NS_PER_SEC;
    constexpr INT NS_PER_HOUR = 60LL * NS_PER_MIN;
    constexpr INT NS_PER_DAY = 24LL * NS_PER_HOUR;

    INT floorDiv(INT value, INT divisor)
    {
        INT quotient = value / divisor;
        const INT remainder = value % divisor;

        if (remainder != 0 && value < 0)
            --quotient;

        return quotient;
    }

    INT positiveMod(INT value, INT divisor)
    {
        INT remainder = value % divisor;

        if (remainder < 0)
            remainder += divisor;

        return remainder;
    }

    INT checkedAdd(INT left, INT right, const char* operation)
    {
        if (right > 0 && left > std::numeric_limits<INT>::max() - right)
        {
            throw std::runtime_error(
                std::string("time: overflow while ") + operation + "."
            );
        }

        if (right < 0 && left < std::numeric_limits<INT>::min() - right)
        {
            throw std::runtime_error(
                std::string("time: underflow while ") + operation + "."
            );
        }

        return left + right;
    }

    INT checkedMultiply(INT value, INT factor, const char* operation)
    {
        if (value > 0 && value > std::numeric_limits<INT>::max() / factor)
        {
            throw std::runtime_error(
                std::string("time: overflow while ") + operation + "."
            );
        }

        if (value < 0 && value < std::numeric_limits<INT>::min() / factor)
        {
            throw std::runtime_error(
                std::string("time: underflow while ") + operation + "."
            );
        }

        return value * factor;
    }

    INT secondsToNanoseconds(
        INT seconds,
        INT fractionalNs = 0
    )
    {
        return checkedAdd(
            checkedMultiply(seconds, NS_PER_SEC, "converting seconds"),
            fractionalNs,
            "converting seconds"
        );
    }

    INT floatingToNanoseconds(
        FLT value,
        const char* name
    )
    {
        if (!std::isfinite(value))
        {
            throw std::runtime_error(
                std::string("time.") + name + "() expects a finite number."
            );
        }

        const long double nanoseconds =
            std::round(
                static_cast<long double>(value) *
                static_cast<long double>(NS_PER_SEC)
            );

        if (
            nanoseconds < static_cast<long double>(std::numeric_limits<INT>::min()) ||
            nanoseconds > static_cast<long double>(std::numeric_limits<INT>::max())
        )
        {
            throw std::runtime_error(
                std::string("time.") + name + "() is outside the supported range."
            );
        }

        return static_cast<INT>(nanoseconds);
    }

    std::time_t checkedTimeT(INT seconds)
    {
        const long double value = static_cast<long double>(seconds);
        const long double minimum =
            static_cast<long double>(std::numeric_limits<std::time_t>::lowest());
        const long double maximum =
            static_cast<long double>(std::numeric_limits<std::time_t>::max());

        if (value < minimum || value > maximum)
        {
            throw std::runtime_error(
                "time: timestamp is outside the platform calendar range."
            );
        }

        return static_cast<std::time_t>(seconds);
    }

    std::tm localTimeFromSeconds(std::time_t timestamp)
    {
        std::tm result{};

#if defined(_WIN32)
        if (localtime_s(&result, &timestamp) != 0)
        {
            throw std::runtime_error(
                "time: failed to convert the timestamp to local time."
            );
        }
#else
        if (localtime_r(&timestamp, &result) == nullptr)
        {
            throw std::runtime_error(
                "time: failed to convert the timestamp to local time."
            );
        }
#endif

        return result;
    }

    std::tm getLocalTime(INT timestampNs)
    {
        const INT wholeSeconds = floorDiv(timestampNs, NS_PER_SEC);
        return localTimeFromSeconds(checkedTimeT(wholeSeconds));
    }

    INT getSubsecondNs(INT timestampNs)
    {
        return positiveMod(timestampNs, NS_PER_SEC);
    }

    const TimeObject* getTimeObject(const RuntimeValue& value)
    {
        if (!value.isObject())
            return nullptr;

        return dynamic_cast<const TimeObject*>(value.getObject());
    }

    TimeObject* getTimeObject(RuntimeValue* value)
    {
        if (value == nullptr || !value->isObject())
            return nullptr;

        return dynamic_cast<TimeObject*>(value->getObject());
    }

    const TimeObject& requireTimeObject(
        const VEC<RuntimeValue>& args,
        const char* method
    )
    {
        if (args.size() != 1)
        {
            throw std::runtime_error(
                std::string("time.") + method + "() expects no arguments."
            );
        }

        const TimeObject* object = getTimeObject(args[0]);

        if (object == nullptr)
        {
            throw std::runtime_error(
                std::string("time.") + method + "() expects a time object."
            );
        }

        return *object;
    }

    TimeObject& requireMutableTimeObject(
        VEC<RuntimeValue*>& args,
        const char* method,
        std::size_t expectedSize = 2
    )
    {
        if (args.size() != expectedSize)
        {
            throw std::runtime_error(
                std::string("time.") + method + "() received an invalid number of arguments."
            );
        }

        TimeObject* object = getTimeObject(args[0]);

        if (object == nullptr)
        {
            throw std::runtime_error(
                std::string("time.") + method + "() receiver is not a time object."
            );
        }

        return *object;
    }

    INT requireInteger(
        const RuntimeValue* value,
        const char* method
    )
    {
        if (value == nullptr || !value->is<INT>())
        {
            throw std::runtime_error(
                std::string("time.") + method + "() expects an integer."
            );
        }

        return value->get<INT>();
    }

    FLT requireNumber(
        const RuntimeValue* value,
        const char* method
    )
    {
        if (value == nullptr)
        {
            throw std::runtime_error(
                std::string("time.") + method + "() received a null argument."
            );
        }

        if (value->is<INT>())
            return static_cast<FLT>(value->get<INT>());

        if (value->is<FLT>())
            return value->get<FLT>();

        throw std::runtime_error(
            std::string("time.") + method + "() expects an integer or float."
        );
    }

    RuntimeValue createTimeValue(INT timestampNs)
    {
        RuntimeObjectType* type =
            runtime.objects.findType(TIME_TYPE_NAME);

        if (type == nullptr)
        {
            throw std::runtime_error(
                "time: type is not initialized. Import the time library first."
            );
        }

        auto object = runtime.objects.createObject<UnixTimeObject>(
            type->getID(),
            timestampNs
        );

        return RuntimeValue::fromObject(std::move(object));
    }

    bool sameCalendarFields(const std::tm& left, const std::tm& right)
    {
        return left.tm_year == right.tm_year &&
               left.tm_mon == right.tm_mon &&
               left.tm_mday == right.tm_mday &&
               left.tm_hour == right.tm_hour &&
               left.tm_min == right.tm_min &&
               left.tm_sec == right.tm_sec;
    }

    INT calendarToTimestampNs(
        std::tm calendar,
        INT fractionalNs,
        BOOL requireExact
    )
    {
        const std::tm requested = calendar;
        calendar.tm_isdst = -1;

        const std::time_t timestamp = std::mktime(&calendar);
        const std::tm normalized = localTimeFromSeconds(timestamp);

        if (requireExact && !sameCalendarFields(requested, normalized))
        {
            throw std::runtime_error(
                "time: the supplied local calendar date or time does not exist."
            );
        }

        const INT seconds = static_cast<INT>(timestamp);
        return secondsToNanoseconds(seconds, fractionalNs);
    }

    INT calendarToTimestampNs(
        INT year,
        INT month,
        INT day,
        INT hour,
        INT minute,
        INT second,
        INT millisecond,
        INT nanosecond
    )
    {
        if (month < 1 || month > 12)
            throw std::runtime_error("time.create() month must be between 1 and 12.");
        if (day < 1 || day > 31)
            throw std::runtime_error("time.create() day must be between 1 and 31.");
        if (hour < 0 || hour > 23)
            throw std::runtime_error("time.create() hour must be between 0 and 23.");
        if (minute < 0 || minute > 59)
            throw std::runtime_error("time.create() minute must be between 0 and 59.");
        if (second < 0 || second > 59)
            throw std::runtime_error("time.create() second must be between 0 and 59.");
        if (millisecond < 0 || millisecond > 999)
            throw std::runtime_error("time.create() millisecond must be between 0 and 999.");
        if (nanosecond < 0 || nanosecond > 999999)
            throw std::runtime_error("time.create() nanosecond must be between 0 and 999999.");
        if (
            year < static_cast<INT>(std::numeric_limits<int>::lowest()) + 1900LL ||
            year > static_cast<INT>(std::numeric_limits<int>::max()) + 1900LL
        )
        {
            throw std::runtime_error("time.create() year is outside the supported range.");
        }

        std::tm calendar{};
        calendar.tm_year = static_cast<int>(year - 1900);
        calendar.tm_mon = static_cast<int>(month - 1);
        calendar.tm_mday = static_cast<int>(day);
        calendar.tm_hour = static_cast<int>(hour);
        calendar.tm_min = static_cast<int>(minute);
        calendar.tm_sec = static_cast<int>(second);
        calendar.tm_isdst = -1;

        const INT fractionalNs =
            millisecond * NS_PER_MS + nanosecond;

        return calendarToTimestampNs(
            calendar,
            fractionalNs,
            true
        );
    }

    void replaceCalendar(
        TimeObject& object,
        const std::function<void(std::tm&)>& update,
        BOOL requireExact = true
    )
    {
        std::tm calendar = getLocalTime(object.getValue());
        const INT fractionalNs = getSubsecondNs(object.getValue());

        update(calendar);

        object.setValue(
            calendarToTimestampNs(
                calendar,
                fractionalNs,
                requireExact
            )
        );
    }

    INT daysInMonth(INT year, INT month)
    {
        static constexpr INT days[] =
        {
            31, 28, 31, 30, 31, 30,
            31, 31, 30, 31, 30, 31
        };

        if (month < 1 || month > 12)
            throw std::runtime_error("time: month is outside the valid range.");

        const BOOL leapYear =
            (year % 4 == 0 && year % 100 != 0) ||
            (year % 400 == 0);

        if (month == 2 && leapYear)
            return 29;

        return days[month - 1];
    }

    void setCalendarDay(TimeObject& object, INT day)
    {
        if (day < 1 || day > 31)
            throw std::runtime_error("time.setRelativeday() day must be between 1 and 31.");

        replaceCalendar(
            object,
            [day](std::tm& calendar)
            {
                calendar.tm_mday = static_cast<int>(day);
            },
            true
        );
    }

    void setCalendarMonth(TimeObject& object, INT month)
    {
        if (month < 1 || month > 12)
            throw std::runtime_error("time.setRelativemonth() month must be between 1 and 12.");

        replaceCalendar(
            object,
            [month](std::tm& calendar)
            {
                const INT year = static_cast<INT>(calendar.tm_year) + 1900;
                const INT day = static_cast<INT>(calendar.tm_mday);
                calendar.tm_mon = static_cast<int>(month - 1);
                calendar.tm_mday = static_cast<int>(
                    std::min(day, daysInMonth(year, month))
                );
            },
            true
        );
    }

    void setCalendarYear(TimeObject& object, INT year)
    {
        if (
            year < static_cast<INT>(std::numeric_limits<int>::lowest()) + 1900LL ||
            year > static_cast<INT>(std::numeric_limits<int>::max()) + 1900LL
        )
        {
            throw std::runtime_error("time.setRelativeyear() year is outside the supported range.");
        }

        replaceCalendar(
            object,
            [year](std::tm& calendar)
            {
                const INT month = static_cast<INT>(calendar.tm_mon) + 1;
                const INT day = static_cast<INT>(calendar.tm_mday);
                calendar.tm_year = static_cast<int>(year - 1900);
                calendar.tm_mday = static_cast<int>(
                    std::min(day, daysInMonth(year, month))
                );
            },
            true
        );
    }

    template<typename Accessor>
    RuntimeValue readTime(
        const VEC<RuntimeValue>& args,
        const char* method,
        Accessor accessor
    )
    {
        const TimeObject& object = requireTimeObject(args, method);
        return RuntimeValue(accessor(object));
    }

    template<typename Mutator>
    RuntimeValue mutateTime(
        VEC<RuntimeValue*>& args,
        const char* method,
        Mutator mutator
    )
    {
        TimeObject& object = requireMutableTimeObject(args, method);
        const INT value = requireInteger(args[1], method);
        mutator(object, value);
        return RuntimeValue(nullptr);
    }

    template<typename Mutator>
    RuntimeValue addToTime(
        VEC<RuntimeValue*>& args,
        const char* method,
        Mutator mutator
    )
    {
        TimeObject& object = requireMutableTimeObject(args, method);
        const INT value = requireInteger(args[1], method);
        mutator(object, value);
        return RuntimeValue(nullptr);
    }

    void addAbsolute(TimeObject& object, INT value, INT factor, const char* method)
    {
        const INT delta = checkedMultiply(value, factor, method);
        object.setValue(checkedAdd(object.getValue(), delta, method));
    }

    void addCalendar(
        TimeObject& object,
        INT value,
        const char* field
    )
    {
        replaceCalendar(
            object,
            [value, field](std::tm& calendar)
            {
                if (std::string(field) == "day")
                {
                    const INT result =
                        static_cast<INT>(calendar.tm_mday) + value;
                    if (result < std::numeric_limits<int>::lowest() ||
                        result > std::numeric_limits<int>::max())
                    {
                        throw std::runtime_error("time: calendar day increment is out of range.");
                    }
                    calendar.tm_mday = static_cast<int>(result);
                }
                else if (std::string(field) == "month")
                {
                    const INT result =
                        static_cast<INT>(calendar.tm_mon) + value;
                    if (result < std::numeric_limits<int>::lowest() ||
                        result > std::numeric_limits<int>::max())
                    {
                        throw std::runtime_error("time: calendar month increment is out of range.");
                    }
                    calendar.tm_mon = static_cast<int>(result);
                }
                else
                {
                    const INT result =
                        static_cast<INT>(calendar.tm_year) + value;
                    if (result < std::numeric_limits<int>::lowest() ||
                        result > std::numeric_limits<int>::max())
                    {
                        throw std::runtime_error("time: calendar year increment is out of range.");
                    }
                    calendar.tm_year = static_cast<int>(result);
                }
            },
            false
        );
    }

    RuntimeValue setInNsCompatibility(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setin_ns");
        const INT value = requireInteger(args[1], "setin_ns");
        if (value < 0 || value >= NS_PER_SEC)
        {
            throw std::runtime_error(
                "time.setin_ns() nanoseconds must be between 0 and 999999999."
            );
        }

        const INT timestamp = object.getValue();
        const INT subsecond = getSubsecondNs(timestamp);
        object.setValue(timestamp - subsecond + value);
        return RuntimeValue(nullptr);
    }

    INT currentTimestampNs()
    {
        const auto now = std::chrono::system_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            now.time_since_epoch()
        ).count();
    }

    std::tm currentLocalTime()
    {
        return getLocalTime(currentTimestampNs());
    }

    RuntimeValue createFromCalendarVector(const RuntimeValue_Vector& vector)
    {
        if (vector.size() != 8)
        {
            throw std::runtime_error(
                "time.create() calendar vector must contain 8 integers: "
                "year, month, day, hour, min, sec, ms, ns."
            );
        }

        INT values[8]{};

        for (std::size_t index = 0; index < 8; ++index)
        {
            if (!vector.at(static_cast<INT>(index)).is<INT>())
            {
                throw std::runtime_error(
                    "time.create() calendar vector values must be integers."
                );
            }

            values[index] = vector.at(static_cast<INT>(index)).get<INT>();
        }

        return createTimeValue(
            calendarToTimestampNs(
                values[0], values[1], values[2], values[3],
                values[4], values[5], values[6], values[7]
            )
        );
    }

    class TimeLibraryInitializer final
        : public LibraryInitializer,
          public RuntimeObjectTypeInitializer
    {
    public:
        explicit TimeLibraryInitializer(RuntimeObjectManager& manager)
            : RuntimeObjectTypeInitializer(manager, TIME_TYPE_NAME)
        {
            RuntimeObjectType* type = getType();

            if (type == nullptr)
            {
                throw std::runtime_error(
                    "time: failed to register the native Time type."
                );
            }

            struct ReadMethod
            {
                const char* name;
                BuiltinFunc function;
            };

            const ReadMethod readMethods[] =
            {
                {"getyear", nokitime::getyear},
                {"getmonth", nokitime::getmonth},
                {"getday", nokitime::getday},
                {"gethour", nokitime::gethour},
                {"getmin", nokitime::getmin},
                {"getmin_float", nokitime::getmin_float},
                {"getsec", nokitime::getsec},
                {"getsec_float", nokitime::getsec_float},
                {"getms", nokitime::getms},
                {"getns", nokitime::getns},
                {"getRelativeyear", nokitime::getRelativeyear},
                {"getRelativemonth", nokitime::getRelativemonth},
                {"getRelativeday", nokitime::getRelativeday},
                {"getRelativehour", nokitime::getRelativehour},
                {"getRelativemin", nokitime::getRelativemin},
                {"getRelativesec", nokitime::getRelativesec},
                {"getRelativems", nokitime::getRelativems},
                {"getRelativens", nokitime::getRelativens},
                {"formatted", nokitime::formatted},
                {"formated", nokitime::formatted}
            };

            for (const ReadMethod& method : readMethods)
            {
                type->registerMethod(
                    method.name,
                    BuiltinEntry{method.function}
                );
            }

            struct MutableMethod
            {
                const char* name;
                BuiltinMutFunc function;
            };

            const MutableMethod mutableMethods[] =
            {
                {"set", nokitime::set},
                {"setns", nokitime::setns},
                {"setms", nokitime::setms},
                {"setsec", nokitime::setsec},
                {"setsec_float", nokitime::setsec_float},
                {"setmin", nokitime::setmin},
                {"setmin_float", nokitime::setmin_float},
                {"setRelativeyear", nokitime::setRelativeyear},
                {"setRelativemonth", nokitime::setRelativemonth},
                {"setRelativeday", nokitime::setRelativeday},
                {"setRelativehour", nokitime::setRelativehour},
                {"setRelativemin", nokitime::setRelativemin},
                {"setRelativesec", nokitime::setRelativesec},
                {"setRelativems", nokitime::setRelativems},
                {"setRelativens", nokitime::setRelativens},
                {"addns", nokitime::addns},
                {"addms", nokitime::addms},
                {"addsec", nokitime::addsec},
                {"addmin", nokitime::addmin},
                {"addhour", nokitime::addhour},
                {"addday", nokitime::addday},
                {"addmonth", nokitime::addmonth},
                {"addyear", nokitime::addyear},
                // Compatibilidade com os nomes da API anterior.
                {"setin_ns", setInNsCompatibility},
                {"setin_ms", nokitime::setRelativems},
                {"setin_sec", nokitime::setRelativesec},
                {"setin_min", nokitime::setRelativemin},
                {"setin_hour", nokitime::setRelativehour},
                {"setin_day", nokitime::setRelativeday},
                {"setin_month", nokitime::setRelativemonth},
                {"addin_ns", nokitime::addns},
                {"addin_ms", nokitime::addms},
                {"addin_sec", nokitime::addsec},
                {"addin_min", nokitime::addmin},
                {"addin_hour", nokitime::addhour},
                {"addin_day", nokitime::addday},
                {"addin_month", nokitime::addmonth},
                {"addin_year", nokitime::addyear}
            };

            for (const MutableMethod& method : mutableMethods)
            {
                type->registerMethod(
                    method.name,
                    BuiltinEntry{method.function}
                );
            }
        }
    };
}
}

namespace nokitime
{
    std::unique_ptr<LibraryInitializer> createInitializer(
        RuntimeObjectManager& manager
    )
    {
        return std::make_unique<TimeLibraryInitializer>(manager);
    }

    RuntimeValue now(const VEC<RuntimeValue>& args)
    {
        if (!args.empty())
        {
            throw std::runtime_error("time.now() expects no arguments.");
        }

        return createTimeValue(currentTimestampNs());
    }

    RuntimeValue create(const VEC<RuntimeValue>& args)
    {
        if (args.empty())
            return createTimeValue(0);

        if (args.size() == 1)
        {
            const RuntimeValue& argument = args[0];

            if (argument.isObject())
            {
                const TimeObject* source = getTimeObject(argument);
                if (source == nullptr)
                {
                    throw std::runtime_error(
                        "time.create() expects a time object, timestamp, float or calendar vector."
                    );
                }
                return createTimeValue(source->getValue());
            }

            if (argument.is<INT>())
                return createTimeValue(argument.get<INT>());

            if (argument.is<FLT>())
                return createTimeValue(
                    floatingToNanoseconds(argument.get<FLT>(), "create")
                );

            if (argument.isVector())
                return createFromCalendarVector(*argument.getVector());

            throw std::runtime_error(
                "time.create() expects a time object, integer timestamp, "
                "float seconds or an 8-element calendar vector."
            );
        }

        if (args.size() != 8)
        {
            throw std::runtime_error(
                "time.create() expects 0, 1 or 8 arguments."
            );
        }

        for (const RuntimeValue& argument : args)
        {
            if (!argument.is<INT>())
            {
                throw std::runtime_error(
                    "time.create() calendar arguments must be integers."
                );
            }
        }

        return createTimeValue(
            calendarToTimestampNs(
                args[0].get<INT>(), args[1].get<INT>(),
                args[2].get<INT>(), args[3].get<INT>(),
                args[4].get<INT>(), args[5].get<INT>(),
                args[6].get<INT>(), args[7].get<INT>()
            )
        );
    }

    RuntimeValue getrealtimeyear(const VEC<RuntimeValue>& args)
    {
        if (!args.empty())
            throw std::runtime_error("time.getrealtimeyear() expects no arguments.");
        return RuntimeValue(static_cast<INT>(currentLocalTime().tm_year + 1900));
    }

    RuntimeValue getrealtimemonth(const VEC<RuntimeValue>& args)
    {
        if (!args.empty())
            throw std::runtime_error("time.getrealtimemonth() expects no arguments.");
        return RuntimeValue(static_cast<INT>(currentLocalTime().tm_mon + 1));
    }

    RuntimeValue getrealtimeday(const VEC<RuntimeValue>& args)
    {
        if (!args.empty())
            throw std::runtime_error("time.getrealtimeday() expects no arguments.");
        return RuntimeValue(static_cast<INT>(currentLocalTime().tm_mday));
    }

    RuntimeValue getrealtimehour(const VEC<RuntimeValue>& args)
    {
        if (!args.empty())
            throw std::runtime_error("time.getrealtimehour() expects no arguments.");
        return RuntimeValue(static_cast<INT>(currentLocalTime().tm_hour));
    }

    RuntimeValue getrealtimemin(const VEC<RuntimeValue>& args)
    {
        if (!args.empty())
            throw std::runtime_error("time.getrealtimemin() expects no arguments.");
        return RuntimeValue(static_cast<INT>(currentLocalTime().tm_min));
    }

    RuntimeValue getrealtimesec(const VEC<RuntimeValue>& args)
    {
        if (!args.empty())
            throw std::runtime_error("time.getrealtimesec() expects no arguments.");
        return RuntimeValue(static_cast<INT>(currentLocalTime().tm_sec));
    }

    RuntimeValue getyear(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getyear", [](const TimeObject& object)
        {
            return static_cast<INT>(getLocalTime(object.getValue()).tm_year + 1900);
        });
    }

    RuntimeValue getmonth(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getmonth", [](const TimeObject& object)
        {
            return static_cast<INT>(getLocalTime(object.getValue()).tm_mon + 1);
        });
    }

    RuntimeValue getday(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getday", [](const TimeObject& object)
        {
            return static_cast<INT>(getLocalTime(object.getValue()).tm_mday);
        });
    }

    RuntimeValue gethour(const VEC<RuntimeValue>& args)
    {
        return getRelativehour(args);
    }

    RuntimeValue getmin(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getmin", [](const TimeObject& object)
        {
            return floorDiv(object.getValue(), NS_PER_MIN);
        });
    }

    RuntimeValue getmin_float(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getmin_float", [](const TimeObject& object)
        {
            return static_cast<FLT>(object.getValue()) /
                   static_cast<FLT>(NS_PER_MIN);
        });
    }

    RuntimeValue getsec(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getsec", [](const TimeObject& object)
        {
            return floorDiv(object.getValue(), NS_PER_SEC);
        });
    }

    RuntimeValue getsec_float(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getsec_float", [](const TimeObject& object)
        {
            return static_cast<FLT>(object.getValue()) /
                   static_cast<FLT>(NS_PER_SEC);
        });
    }

    RuntimeValue getms(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getms", [](const TimeObject& object)
        {
            return floorDiv(object.getValue(), NS_PER_MS);
        });
    }

    RuntimeValue getns(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getns", [](const TimeObject& object)
        {
            return object.getValue();
        });
    }

    RuntimeValue getRelativeyear(const VEC<RuntimeValue>& args)
    {
        return getyear(args);
    }

    RuntimeValue getRelativemonth(const VEC<RuntimeValue>& args)
    {
        return getmonth(args);
    }

    RuntimeValue getRelativeday(const VEC<RuntimeValue>& args)
    {
        return getday(args);
    }

    RuntimeValue getRelativehour(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getRelativehour", [](const TimeObject& object)
        {
            return static_cast<INT>(getLocalTime(object.getValue()).tm_hour);
        });
    }

    RuntimeValue getRelativemin(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getRelativemin", [](const TimeObject& object)
        {
            return static_cast<INT>(getLocalTime(object.getValue()).tm_min);
        });
    }

    RuntimeValue getRelativesec(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getRelativesec", [](const TimeObject& object)
        {
            return static_cast<INT>(getLocalTime(object.getValue()).tm_sec);
        });
    }

    RuntimeValue getRelativems(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getRelativems", [](const TimeObject& object)
        {
            return getSubsecondNs(object.getValue()) / NS_PER_MS;
        });
    }

    RuntimeValue getRelativens(const VEC<RuntimeValue>& args)
    {
        return readTime(args, "getRelativens", [](const TimeObject& object)
        {
            return getSubsecondNs(object.getValue()) % NS_PER_MS;
        });
    }

    RuntimeValue formatted(const VEC<RuntimeValue>& args)
    {
        const TimeObject& object = requireTimeObject(args, "formatted");
        const std::tm calendar = getLocalTime(object.getValue());
        const INT subsecondNs = getSubsecondNs(object.getValue());

        auto result = std::make_unique<RuntimeValue_Vector>();
        result->pushback(RuntimeValue(static_cast<INT>(calendar.tm_year + 1900)));
        result->pushback(RuntimeValue(static_cast<INT>(calendar.tm_mon + 1)));
        result->pushback(RuntimeValue(static_cast<INT>(calendar.tm_mday)));
        result->pushback(RuntimeValue(static_cast<INT>(calendar.tm_hour)));
        result->pushback(RuntimeValue(static_cast<INT>(calendar.tm_min)));
        result->pushback(RuntimeValue(static_cast<INT>(calendar.tm_sec)));
        result->pushback(RuntimeValue(subsecondNs / NS_PER_MS));
        result->pushback(RuntimeValue(subsecondNs % NS_PER_MS));

        return RuntimeValue(std::move(result));
    }

    RuntimeValue set(VEC<RuntimeValue*>& args)
    {
        if (args.size() < 2)
        {
            throw std::runtime_error(
                "time.set() expects a timestamp, time object, calendar vector "
                "or 8 calendar components."
            );
        }

        TimeObject& target = requireMutableTimeObject(
            args,
            "set",
            args.size()
        );

        if (args.size() == 2)
        {
            RuntimeValue* argument = args[1];
            if (argument == nullptr)
                throw std::runtime_error("time.set() received a null argument.");

            if (argument->isObject())
            {
                const TimeObject* source = getTimeObject(argument);
                if (source == nullptr)
                    throw std::runtime_error("time.set() expects a time object.");
                target.setValue(source->getValue());
                return RuntimeValue(nullptr);
            }

            if (argument->is<INT>())
            {
                target.setValue(argument->get<INT>());
                return RuntimeValue(nullptr);
            }

            if (argument->is<FLT>())
            {
                target.setValue(floatingToNanoseconds(argument->get<FLT>(), "set"));
                return RuntimeValue(nullptr);
            }

            if (argument->isVector())
            {
                const RuntimeValue_Vector* vector = argument->getVector();
                if (vector == nullptr || vector->size() != 8)
                    throw std::runtime_error("time.set() calendar vector must contain 8 values.");

                INT values[8]{};
                for (std::size_t index = 0; index < 8; ++index)
                    values[index] = requireInteger(&vector->at(static_cast<INT>(index)), "set");

                target.setValue(calendarToTimestampNs(
                    values[0], values[1], values[2], values[3],
                    values[4], values[5], values[6], values[7]
                ));
                return RuntimeValue(nullptr);
            }

            throw std::runtime_error(
                "time.set() expects an integer timestamp, float seconds, "
                "time object or calendar vector."
            );
        }

        if (args.size() != 9)
            throw std::runtime_error("time.set() expects 1 or 8 values after the receiver.");

        INT values[8]{};
        for (std::size_t index = 0; index < 8; ++index)
            values[index] = requireInteger(args[index + 1], "set");

        target.setValue(calendarToTimestampNs(
            values[0], values[1], values[2], values[3],
            values[4], values[5], values[6], values[7]
        ));

        return RuntimeValue(nullptr);
    }

    RuntimeValue setns(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setns");
        object.setValue(requireInteger(args[1], "setns"));
        return RuntimeValue(nullptr);
    }

    RuntimeValue setms(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setms");
        object.setValue(checkedMultiply(requireInteger(args[1], "setms"), NS_PER_MS, "setting milliseconds"));
        return RuntimeValue(nullptr);
    }

    RuntimeValue setsec(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setsec");
        object.setValue(checkedMultiply(requireInteger(args[1], "setsec"), NS_PER_SEC, "setting seconds"));
        return RuntimeValue(nullptr);
    }

    RuntimeValue setsec_float(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setsec_float");
        object.setValue(floatingToNanoseconds(requireNumber(args[1], "setsec_float"), "setsec_float"));
        return RuntimeValue(nullptr);
    }

    RuntimeValue setmin(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setmin");
        object.setValue(checkedMultiply(requireInteger(args[1], "setmin"), NS_PER_MIN, "setting minutes"));
        return RuntimeValue(nullptr);
    }

    RuntimeValue setmin_float(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setmin_float");
        const FLT minutes = requireNumber(args[1], "setmin_float");
        if (!std::isfinite(minutes))
            throw std::runtime_error("time.setmin_float() expects a finite number.");
        const long double ns = std::round(
            static_cast<long double>(minutes) * static_cast<long double>(NS_PER_MIN)
        );
        if (ns < static_cast<long double>(std::numeric_limits<INT>::min()) ||
            ns > static_cast<long double>(std::numeric_limits<INT>::max()))
            throw std::runtime_error("time.setmin_float() is outside the supported range.");
        object.setValue(static_cast<INT>(ns));
        return RuntimeValue(nullptr);
    }

    RuntimeValue setRelativeyear(VEC<RuntimeValue*>& args)
    {
        return mutateTime(args, "setRelativeyear", setCalendarYear);
    }

    RuntimeValue setRelativemonth(VEC<RuntimeValue*>& args)
    {
        return mutateTime(args, "setRelativemonth", setCalendarMonth);
    }

    RuntimeValue setRelativeday(VEC<RuntimeValue*>& args)
    {
        return mutateTime(args, "setRelativeday", setCalendarDay);
    }

    RuntimeValue setRelativehour(VEC<RuntimeValue*>& args)
    {
        return mutateTime(args, "setRelativehour", [](TimeObject& object, INT value)
        {
            if (value < 0 || value > 23)
                throw std::runtime_error("time.setRelativehour() hour must be between 0 and 23.");
            replaceCalendar(object, [value](std::tm& calendar)
            {
                calendar.tm_hour = static_cast<int>(value);
            });
        });
    }

    RuntimeValue setRelativemin(VEC<RuntimeValue*>& args)
    {
        return mutateTime(args, "setRelativemin", [](TimeObject& object, INT value)
        {
            if (value < 0 || value > 59)
                throw std::runtime_error("time.setRelativemin() minute must be between 0 and 59.");
            replaceCalendar(object, [value](std::tm& calendar)
            {
                calendar.tm_min = static_cast<int>(value);
            });
        });
    }

    RuntimeValue setRelativesec(VEC<RuntimeValue*>& args)
    {
        return mutateTime(args, "setRelativesec", [](TimeObject& object, INT value)
        {
            if (value < 0 || value > 59)
                throw std::runtime_error("time.setRelativesec() second must be between 0 and 59.");
            replaceCalendar(object, [value](std::tm& calendar)
            {
                calendar.tm_sec = static_cast<int>(value);
            });
        });
    }

    RuntimeValue setRelativems(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setRelativems");
        const INT value = requireInteger(args[1], "setRelativems");
        if (value < 0 || value > 999)
            throw std::runtime_error("time.setRelativems() milliseconds must be between 0 and 999.");

        const INT timestamp = object.getValue();
        const INT subsecond = getSubsecondNs(timestamp);
        object.setValue(
            timestamp - subsecond +
            value * NS_PER_MS +
            (subsecond % NS_PER_MS)
        );
        return RuntimeValue(nullptr);
    }

    RuntimeValue setRelativens(VEC<RuntimeValue*>& args)
    {
        TimeObject& object = requireMutableTimeObject(args, "setRelativens");
        const INT value = requireInteger(args[1], "setRelativens");
        if (value < 0 || value >= NS_PER_MS)
            throw std::runtime_error("time.setRelativens() nanosecond remainder must be between 0 and 999999.");

        const INT timestamp = object.getValue();
        const INT subsecond = getSubsecondNs(timestamp);
        object.setValue(
            timestamp - subsecond +
            (subsecond / NS_PER_MS) * NS_PER_MS +
            value
        );
        return RuntimeValue(nullptr);
    }

    RuntimeValue addns(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addns", [](TimeObject& object, INT value)
        {
            object.setValue(checkedAdd(object.getValue(), value, "adding nanoseconds"));
        });
    }

    RuntimeValue addms(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addms", [](TimeObject& object, INT value)
        {
            addAbsolute(object, value, NS_PER_MS, "adding milliseconds");
        });
    }

    RuntimeValue addsec(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addsec", [](TimeObject& object, INT value)
        {
            addAbsolute(object, value, NS_PER_SEC, "adding seconds");
        });
    }

    RuntimeValue addmin(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addmin", [](TimeObject& object, INT value)
        {
            addAbsolute(object, value, NS_PER_MIN, "adding minutes");
        });
    }

    RuntimeValue addhour(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addhour", [](TimeObject& object, INT value)
        {
            addAbsolute(object, value, NS_PER_HOUR, "adding hours");
        });
    }

    RuntimeValue addday(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addday", [](TimeObject& object, INT value)
        {
            addAbsolute(object, value, NS_PER_DAY, "adding days");
        });
    }

    RuntimeValue addmonth(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addmonth", [](TimeObject& object, INT value)
        {
            addCalendar(object, value, "month");
        });
    }

    RuntimeValue addyear(VEC<RuntimeValue*>& args)
    {
        return addToTime(args, "addyear", [](TimeObject& object, INT value)
        {
            addCalendar(object, value, "year");
        });
    }
}

Library createTimeLibrary()
{
    return Library
    {
        "time",
        {
            {"now", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::now)}},
            {"create", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::create)}},
            // Alias para projetos que ainda usam time.set(...) como factory.
            {"set", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::create)}},
            {"getrealtimeyear", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::getrealtimeyear)}},
            {"getrealtimemonth", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::getrealtimemonth)}},
            {"getrealtimeday", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::getrealtimeday)}},
            {"getrealtimehour", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::getrealtimehour)}},
            {"getrealtimemin", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::getrealtimemin)}},
            {"getrealtimesec", BuiltinEntry{static_cast<BuiltinFunc>(nokitime::getrealtimesec)}}
        },
        {},
        nokitime::createInitializer
    };
}
