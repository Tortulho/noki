#ifndef NOKI_ARRAY_HPP
#define NOKI_ARRAY_HPP

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "lib.hpp"
#include "runtimeobject.hpp"
#include "runtimeval.hpp"

class RuntimeObjectManager;
class LibraryInitializer;

// ---------------------------------------------------------------------
// Tipos auxiliares Noki.
// As macros em maiúsculas identificam os tipos/elementos do Runtime.
// ---------------------------------------------------------------------

#define INT int64_t
#define FLT double
#define BOOL bool
#define STR std::string
#define VEC std::vector

#define isINT is<INT>
#define isFLT is<FLT>
#define isBOOL is<BOOL>
#define isSTRING is<STR>
#define isVEC isVector

#define getINT get<INT>
#define getFLT get<FLT>
#define getBOOL get<BOOL>
#define getSTRING get<STR>
#define getVEC getVector

#define mutableArgs std::vector<RuntimeValue*>& args
#define fixedArgs const std::vector<RuntimeValue>& args

namespace array
{
    inline constexpr const char* LIBRARY_NAME = "array_native";
    inline constexpr const char* RUNTIME_TYPE_NAME = "NativeArray";

    enum class ElementType
    {
        INT_TYPE,
        FLOAT_TYPE,
        BOOL_TYPE,
        STRING_TYPE,
        VECTOR_TYPE,
        ARRAY_TYPE,
        OBJECT_TYPE
    };

    class Array : public RuntimeObject
    {
    protected:
        // Distinct wrapper type keeps the recursive Array alternative
        // separate from the generic object alternative in std::variant.
        // It can own either a native Array or a Noki Array class instance.
        struct ArrayElement
        {
            std::unique_ptr<RuntimeObject> object;
        };

    public:
        static constexpr INT END =
            std::numeric_limits<INT>::max();

        Array(
            RuntimeObjectManager* manager,
            RuntimeObjectTypeID typeID,
            ElementType elementType
        );

        ~Array() override;

        Array(const Array&) = delete;
        Array& operator=(const Array&) = delete;
        Array(Array&&) = delete;
        Array& operator=(Array&&) = delete;

        std::unique_ptr<RuntimeObject> clone() const override;

        // Informação e identificação do tipo armazenado.
        STR getType() const noexcept;
        ElementType getElementType() const noexcept;
        virtual STR getDescription() const;

        static ElementType parseElementType(const STR& type);
        static STR elementTypeName(ElementType type);

        // Conversão do conteúdo para outro tipo suportado.
        void convertToType(const STR& type);

        // Operações comuns a todos os tipos de armazenamento.
        std::size_t size() const noexcept;
        bool empty() const noexcept;
        void reserve(std::size_t capacity);
        void clear() noexcept;

        // Índices negativos são relativos ao fim do array.
        // Os intervalos seguem a convenção [from, until).
        // END representa o fim do array.
        std::size_t normalizeIndex(INT position) const;
        std::size_t normalizeInsertPosition(INT position) const;
        std::pair<std::size_t, std::size_t> normalizeRange(
            INT from,
            INT until = END
        ) const;

        // Consulta e modificação de elementos.
        RuntimeValue get(INT position) const;
        RuntimeValue pop(INT position);
        RuntimeValue pop(INT from, INT until);
        void modify(INT position, const RuntimeValue& value);
        void modify(INT position, RuntimeValue&& value);

        // Inserção e expansão.
        void append(const RuntimeValue& value);
        void append(RuntimeValue&& value);
        void insert(INT position, const RuntimeValue& value);
        void insert(INT position, RuntimeValue&& value);
        void add(const RuntimeValue& value);
        void add(RuntimeValue&& value);
        void extend(const Array& source);
        void extend(const RuntimeValue_Vector& source);

        // Procura, contagem, substituição e remoção usam igualdade
        // definida pela biblioteca, sem necessidade de callback Noki.
        INT find(
            const RuntimeValue& value,
            INT from = 0,
            INT until = END
        ) const;

        std::size_t count(
            const RuntimeValue& value,
            INT from = 0,
            INT until = END
        ) const;

        std::size_t replace(
            const RuntimeValue& oldValue,
            const RuntimeValue& newValue,
            std::size_t maxReplacements =
                std::numeric_limits<std::size_t>::max(),
            INT from = 0,
            INT until = END
        );

        // Remove todas as ocorrências de value dentro de [from, until).
        // Devolve o número de elementos removidos e preserva a ordem.
        //
        // Igualdade suportada:
        //   - int/float: igualdade numérica, incluindo comparação int-float;
        //   - bool: igualdade booleana;
        //   - string: igualdade de conteúdo;
        //   - vector: igualdade profunda, elemento a elemento;
        //   - array: igualdade estrutural recursiva;
        //   - object: identidade da instância (mesmo endereço C++).
        //
        // Vectors podem conter valores dos tipos acima; a comparação
        // recursiva aplica as mesmas regras a cada elemento.
        std::size_t remove(
            const RuntimeValue& value,
            INT from = 0,
            INT until = END
        );

        // Ordenação ascendente suportada para:
        //   - int, float e string;
        //   - vector, por ordem lexicográfica dos seus elementos,
        //     desde que os vectors internos sejam homogéneos e contenham
        //     apenas int, float ou string.
        // Os vectors internos não vazios do mesmo Array têm de utilizar
        // o mesmo tipo de elemento. Vectors vazios são permitidos e ficam
        // antes dos vectors não vazios. NaN fica depois dos restantes
        // valores float. bool, array e object não são ordenáveis nesta
        // versão.
        void sort();

    protected:
        // O armazenamento concreto é definido pelo tipo de elemento.
        // RuntimeValue_Vector e RuntimeObject são mantidos por unique_ptr
        // para preservar a propriedade exclusiva e permitir recursividade.
        std::variant<
            VEC<INT>,
            VEC<FLT>,
            VEC<BOOL>,
            VEC<STR>,
            VEC<std::unique_ptr<RuntimeValue_Vector>>,
            VEC<ArrayElement>,
            VEC<std::unique_ptr<RuntimeObject>>
        > data;

        ElementType elementType;

        // Igualdade partilhada por find/count/replace/remove.
        // Arrays e vectors são comparados recursivamente; objectos
        // genéricos são comparados por identidade.
        static BOOL valuesEqual(
            const RuntimeValue& left,
            const RuntimeValue& right
        );

        BOOL equals(const Array& other) const;
        BOOL containsArray(const Array* candidate) const;
        BOOL elementEquals(
            std::size_t index,
            const RuntimeValue& value
        ) const;

        template<typename StorageType>
        StorageType* getStorage() noexcept
        {
            return std::get_if<StorageType>(&data);
        }

        template<typename StorageType>
        const StorageType* getStorage() const noexcept
        {
            return std::get_if<StorageType>(&data);
        }
    };

    // Acesso seguro ao Array nativo, directamente ou através da
    // instância da classe-fachada Noki que guarda o campo _native.
    bool isARRAY(const RuntimeValue& value) noexcept;
    Array* getARRAY(RuntimeValue& value) noexcept;
    const Array* getARRAY(const RuntimeValue& value) noexcept;

    // -----------------------------------------------------------------
    // Inicialização e funções exportadas para o Runtime Noki.
    // -----------------------------------------------------------------

    std::unique_ptr<LibraryInitializer> createInitializer(
        RuntimeObjectManager& manager
    );

    /*
        array.create(type)
        array.create(type, objects)

        type:
        string
        int
        float
        vector
        array
        bool
        object

        A entrada é mutável porque a criação pode transferir a
        propriedade de objectos, arrays ou vectors Noki recebidos.
    */
    RuntimeValue create(mutableArgs);

    /*
        array.getType()
        Devolve o tipo de elementos armazenado.
    */
    RuntimeValue getType(fixedArgs);

    /*
        array.size()
        Devolve o número de elementos.
    */
    RuntimeValue size(fixedArgs);

    /*
        array.empty()
        Indica se o array não contém elementos.
    */
    RuntimeValue empty(fixedArgs);

    /*
        array.get(position)
        Devolve o elemento na posição indicada.
    */
    RuntimeValue get(fixedArgs);

    /*
        array.find(value)
        array.find(value, from_position)
        array.find(value, interval)
        array.find(value, from_position, until_position)

        O intervalo é [from_position, until_position). Com um único
        argumento inteiro adicional, este representa from_position.
        A comparação usa as regras internas da biblioteca; não requer
        nem aceita callbacks Noki nesta versão do Runtime.
    */
    RuntimeValue find(fixedArgs);

    /*
        array.count(value)
        Conta as ocorrências do valor no array.
        Utiliza as regras de igualdade internas da biblioteca.
    */
    RuntimeValue count(fixedArgs);

    /*
        array.modify(position, newValue)
        Substitui o elemento na posição indicada.
    */
    RuntimeValue modify(mutableArgs);

    /*
        array.replace(oldValue, newValue)
        array.replace(oldValue, newValue, times)
        array.replace(oldValue, newValue, interval)
        array.replace(oldValue, newValue, first_position, until_position)

        Devolve o número de elementos substituídos.
        Utiliza as regras de igualdade internas da biblioteca.
    */
    RuntimeValue replace(mutableArgs);

    /*
        array.convertto(newtype)
        Converte os elementos para o novo tipo, quando possível.
    */
    RuntimeValue convertto(mutableArgs);

    /*
        array.append(value)
        Acrescenta um elemento ao fim do array.
    */
    RuntimeValue append(mutableArgs);

    /*
        array.add(value)
        Operação de adição ao array (alias de append nesta versão).
    */
    RuntimeValue add(mutableArgs);

    /*
        array.extend(array)
        array.extend(vector)
        Acrescenta os elementos de outro array ou vector.
    */
    RuntimeValue extend(mutableArgs);

    /*
        array.remove(value, interval)
        array.remove(value, from_position, until_position)

        Remove todas as ocorrências de value dentro do intervalo
        [from_position, until_position), preservando a ordem dos restantes
        elementos. Devolve a quantidade removida.

        Igualdade suportada:
          - int e float: igualdade numérica, incluindo int-float;
          - bool: igualdade booleana;
          - string: igualdade de conteúdo;
          - vector: igualdade profunda, elemento a elemento;
          - array: igualdade estrutural recursiva;
          - object: identidade da instância C++.

        A comparação de vectors aplica recursivamente estas regras.
        Não é necessário passar uma função de comparação Noki.
    */
    RuntimeValue remove(mutableArgs);

    /*
        array.pop(position)
        array.pop(from_position, until_position)
        Remove e devolve um elemento ou um intervalo de elementos.
    */
    RuntimeValue pop(mutableArgs);

    /*
        array.clear()
        Remove todos os elementos.
    */
    RuntimeValue clear(mutableArgs);

    /*
        array.sort()
        Ordena por ordem ascendente:
          - arrays de int;
          - arrays de float;
          - arrays de string;
          - arrays de vector, por ordem lexicográfica.

        Para ordenar arrays de vector, cada vector interno tem de ser
        homogéneo e conter apenas int, float ou string. Todos os vectors
        internos não vazios do mesmo array têm de usar o mesmo tipo de
        elemento. Vectors vazios são permitidos e ficam primeiro.

        NaN fica depois dos restantes valores float. bool, array e object
        não são suportados por sort() nesta versão. Não é possível fornecer
        um comparador Noki, porque funções Noki ainda não são valores
        passáveis como argumentos para bibliotecas C++.
    */
    RuntimeValue sort(mutableArgs);
}

// A biblioteca C++ é registada como "array_native" para não colidir
// com o módulo Noki público "array".
Library create_array_Library();

#endif // NOKI_ARRAY_HPP
