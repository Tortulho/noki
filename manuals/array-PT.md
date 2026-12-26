# Noki — Biblioteca Array

**Idioma:** Português (Portugal)  
**Fonte da API:** `nokilibs/libnoki/array.noki` e `nokilibs/libcpp/array/array.cpp` do ficheiro `noki2.zip`

## 1. Introdução

A biblioteca `array` disponibiliza um contentor tipado e de tamanho dinâmico. Ao contrário de um `vector` do Noki, um `Array` armazena elementos de um único tipo previamente declarado. O tamanho pode variar, mas o tipo dos elementos mantém-se até ser utilizada a operação `convertto()`.

Importa a biblioteca com:

```noki
import array
```

A classe pública Noki chama-se `Array`. A sua implementação utiliza a biblioteca nativa `array_native`.

## 2. Tipos de elementos suportados

Um `Array` tem de ser criado com um dos seguintes nomes de tipo, escritos exactamente desta forma:

| Nome do tipo | Elementos aceites |
|---|---|
| `int` | Inteiros Noki |
| `float` | Números de vírgula flutuante Noki |
| `bool` | `true` ou `false` |
| `string` | Strings |
| `vector` | Vectors Noki; cada vector completo conta como um elemento do Array |
| `array` | Outras instâncias de `Array` |
| `object` | Objectos não nulos do Runtime Noki |

O nome do tipo distingue maiúsculas de minúsculas. Por exemplo, utiliza `Array("int")`, e não `Array("Integer")`.

O tipo dos elementos é estrito. Um `Array("int")` não aceita um `float`, e um `Array("float")` não aceita um `int`, a menos que o Array seja primeiro convertido. A biblioteca não promove automaticamente os valores quando são adicionados ou modificados elementos.

Os elementos do tipo `vector` podem conter vários tipos, porque cada vector é armazenado como um único elemento. A ordenação de um `Array<vector>` tem restrições adicionais, explicadas na secção [Ordenação](#12-ordenação).

## 3. Criar um Array

### Array vazio

Podes utilizar o construtor `Array` ou a função auxiliar `create()`:

```noki
import array

numbers = Array("int")
words = create("string")
```

### Array com valores iniciais

Passa um vector Noki como segundo argumento do construtor ou utiliza `createFrom()`:

```noki
numbers = Array("int", [10, 20, 30])
words = createFrom("string", ["red", "green", "blue"])
```

O vector inicial tem de conter valores compatíveis com o tipo declarado para o Array. Todos os elementos são verificados; valores incompatíveis provocam um erro de Runtime.

### Referência de criação

| Expressão | Resultado |
|---|---|
| `Array(type)` | Cria um Array vazio |
| `Array(type, values)` | Cria um Array e inicializa-o a partir de um vector |
| `create(type)` | Função auxiliar que cria um Array vazio |
| `createFrom(type, values)` | Função auxiliar que cria um Array com valores iniciais |

`type` tem de ser um dos sete nomes indicados acima. `values` tem de ser um vector Noki.

## 4. Informação e acesso aos elementos

### `getType()`

Devolve o nome do tipo dos elementos, sob a forma de string.

```noki
numbers = Array("int", [10, 20, 30])
println(numbers.getType())
```

Resultado:

```text
int
```

### `size()`

Devolve o número de elementos do Array.

```noki
println(numbers.size())
```

### `empty()`

Devolve `true` quando o Array não contém elementos; caso contrário, devolve `false`.

### `get(position)`

Devolve o elemento na posição indicada, sem o remover.

```noki
numbers = Array("int", [10, 20, 30])
println(numbers.get(1))
println(numbers.get(-1))
```

Resultado:

```text
20
30
```

### Índices negativos

As posições aceitam índices negativos, contados a partir do fim:

| Índice | Significado |
|---:|---|
| `0` | Primeiro elemento |
| `1` | Segundo elemento |
| `-1` | Último elemento |
| `-2` | Penúltimo elemento |
| `-size()` | Primeiro elemento |

Um índice fora dos limites válidos provoca um erro de Runtime.

**Nota sobre a apresentação:** no Runtime actual, imprimir directamente um objecto `Array` apresenta `<object>` em vez do seu conteúdo. Para consultar os valores, obtém-nos com `get()` e imprime-os individualmente.

## 5. Modificar elementos

### `modify(position, value)`

Substitui o elemento na posição indicada. O novo valor tem de corresponder ao tipo declarado para o Array.

```noki
numbers = Array("int", [10, 20, 30])
numbers.modify(1, 99)

println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
```

Resultado:

```text
10
99
30
```

`modify()` altera o Array e devolve `null`.

## 6. Adicionar elementos

### `append(value)`

Adiciona um elemento ao fim do Array.

```noki
numbers = Array("int", [1, 2])
numbers.append(3)
```

### `add(value)`

É um alias de `append()`. Também adiciona exactamente um elemento ao fim do Array.

```noki
numbers.add(4)
```

### Adicionar um Array como elemento

Num `Array("array")`, as operações `append(Array)` e `add(Array)` adicionam o Array recebido como um único elemento interno. Não juntam os seus elementos ao Array de destino.

### `extend(other)`

Adiciona todos os elementos de outro Array ou de um vector Noki.

```noki
numbers = Array("int", [1, 2])
numbers.extend([3, 4])

moreNumbers = Array("int", [5, 6])
numbers.extend(moreNumbers)

println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
println(numbers.get(4))
println(numbers.get(5))
```

Resultado:

```text
1
2
3
4
5
6
```

Quando a origem é outro Array, ambos têm de possuir o mesmo tipo de elementos. Quando a origem é um vector, todos os seus valores têm de corresponder ao tipo do Array de destino.

`append()`, `add()` e `extend()` alteram o Array de destino e devolvem `null`.

## 7. Procurar elementos

### `find(value)`

Devolve o índice da primeira ocorrência do valor. Se não encontrar correspondência, devolve `-1`.

```noki
numbers = Array("int", [10, 20, 30, 20])

println(numbers.find(20))
println(numbers.find(99))
```

Resultado:

```text
1
-1
```

### Procurar a partir de uma posição

`find(value, from_position)` procura a partir da posição indicada até ao fim do Array.

```noki
numbers = Array("int", [10, 20, 30, 20])
println(numbers.find(20, 2))
```

Resultado:

```text
3
```

### Procurar dentro de um intervalo

Os intervalos seguem a convenção semiaberta `[from, until)`: a posição inicial está incluída e a posição `until` é excluída. Depois de normalizados, os dois limites têm de estar dentro dos limites do Array; `size()` é uma posição final exclusiva válida. Os limites negativos são interpretados relativamente ao fim do Array.

O intervalo pode ser passado como um vector com exactamente dois inteiros:

```noki
numbers = Array("int", [10, 20, 30, 20, 40])
println(numbers.find(20, [2, 5]))
```

Também pode ser passado através de dois argumentos inteiros:

```noki
println(numbers.find(20, 2, 5))
```

Ambos os exemplos procuram nas posições `2`, `3` e `4`.

### `count(value)`

Devolve o número total de ocorrências de `value` em todo o Array.

```noki
numbers = Array("int", [10, 20, 30, 20])
println(numbers.count(20))
```

Resultado:

```text
2
```

Na interface Noki actual, `count()` não disponibiliza um argumento para limitar a pesquisa a um intervalo.

## 8. Substituir valores

### `replace(old_value, new_value)`

Substitui todas as ocorrências de `old_value` por `new_value` e devolve o número de substituições efectuadas.

```noki
numbers = Array("int", [1, 2, 2, 3, 2])
replaced = numbers.replace(2, 9)

println(replaced)
println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
println(numbers.get(4))
```

Resultado:

```text
3
1
9
9
3
9
```

### Limitar o número de substituições

Passa `times` como terceiro argumento, depois do valor antigo e do novo valor:

```noki
numbers = Array("int", [2, 2, 2, 2])
replaced = numbers.replace(2, 9, 2)
```

São substituídas, no máximo, duas ocorrências. `times` tem de ser um inteiro não negativo. O valor `0` não efectua substituições.

### Substituir dentro de um intervalo

Passa um vector com dois inteiros ou duas posições inteiras:

```noki
numbers.replace(2, 9, [1, 4])
# Equivalente a:
numbers.replace(2, 9, 1, 4)
```

O intervalo segue a convenção `[from, until)`. O método devolve o número de elementos substituídos. Existe também uma sobrecarga específica `replace(Array, Array)` para substituir Arrays internos utilizando igualdade estrutural.

## 9. Remover elementos

### `remove(value, interval)`

Remove **todas** as ocorrências de `value` dentro do intervalo indicado. O intervalo tem de ser passado como um vector com exactamente dois inteiros.

```noki
numbers = Array("int", [1, 2, 3, 2, 4, 2])
removed = numbers.remove(2, [0, 5])

println(removed)
println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
```

Resultado:

```text
2
1
3
4
2
```

### `remove(value, from_position, until_position)`

A mesma operação pode ser escrita com duas posições inteiras:

```noki
numbers = Array("int", [1, 2, 3, 2, 4, 2])
removed = numbers.remove(2, 0, 5)
```

A posição final não está incluída. Os elementos fora do intervalo não são inspeccionados. A ordem relativa dos elementos restantes é preservada. O método devolve o número de elementos removidos.

Ao contrário de `find()` e `replace()`, `remove()` exige um intervalo explícito na interface Noki actual.

## 10. Remover e obter elementos com `pop()`

### `pop(position)`

Remove o elemento na posição indicada e devolve esse elemento.

```noki
numbers = Array("int", [10, 20, 30])
value = numbers.pop(1)

println(value)
println(numbers.get(0))
println(numbers.get(1))
```

Resultado:

```text
20
10
30
```

Também aceita posições negativas.

### `pop(from_position, until_position)`

Remove o intervalo `[from_position, until_position)` e devolve os valores removidos num novo vector Noki.

```noki
numbers = Array("int", [10, 20, 30, 40, 50])
removed = numbers.pop(1, 4)

println(removed)
println(numbers.get(0))
println(numbers.get(1))
```

Resultado:

```text
[20, 30, 40]
10
50
```

O segundo argumento é a posição final exclusiva. Ao contrário de `remove()`, esta versão de `pop()` devolve os elementos removidos, e não uma contagem.

## 11. Converter o tipo dos elementos

### `convertto(new_type)`

Tenta converter todos os elementos para um novo tipo. A operação suporta conversões entre os quatro tipos escalares: `int`, `float`, `bool` e `string`.

```noki
numbers = Array("int", [1, 2, 3])
numbers.convertto("string")

println(numbers.getType())
println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
```

Resultado:

```text
string
1
2
3
```

Os valores são agora strings, apesar de a sua representação impressa parecer numérica.

Regras de conversão suportadas:

| Tipo de destino | Valores de origem aceites |
|---|---|
| `int` | `int`; `bool` (`true` → `1`, `false` → `0`); `float` finito sem parte decimal; `string` com um inteiro decimal |
| `float` | `float`; `int`; `bool` (`true` → `1.0`, `false` → `0.0`); `string` numérica |
| `bool` | `bool`; `int` (`0` → `false`, restantes valores → `true`); `float` (`0.0` → `false`, restantes valores → `true`); string exactamente igual a `"true"`, `"false"`, `"1"` ou `"0"` |
| `string` | `string`; `int`; `float`; `bool` (`"true"` ou `"false"`) |

Não são suportadas conversões de ou para tipos compostos (`vector`, `array` e `object`). A conversão também pode falhar quando um valor não pode ser representado no tipo de destino. Por exemplo, um `float` com parte decimal não pode ser convertido para `int`.

Quando é bem-sucedido, `convertto()` altera o Array e devolve `null`.

## 12. Ordenação

### `sort()`

Ordena o Array por ordem crescente. A implementação actual suporta:

- `Array("int")`
- `Array("float")`
- `Array("string")`
- `Array("vector")`, respeitando as condições descritas abaixo

```noki
numbers = Array("int", [8, 2, 5, 1])
numbers.sort()

println(numbers.get(0))
println(numbers.get(1))
println(numbers.get(2))
println(numbers.get(3))
```

Resultado:

```text
1
2
5
8
```

A ordenação é estável: a ordem relativa dos elementos iguais é preservada.

### Ordenar um `Array<vector>`

Um `Array<vector>` é ordenado lexicograficamente: os elementos são comparados da esquerda para a direita e o primeiro elemento diferente determina a ordem. Se todos os elementos comuns forem iguais, o vector mais curto fica primeiro.

Aplicam-se as seguintes condições:

1. Cada vector interno não vazio só pode conter um tipo escalar: `int`, `float` ou `string`.
2. Todos os vectors não vazios do mesmo Array têm de utilizar o mesmo tipo escalar.
3. São permitidos vectors vazios, que ficam antes dos vectors não vazios.
4. Não é possível ordenar um vector nulo.

Nos Arrays de `float`, os valores `NaN` são colocados depois dos restantes valores.

Nesta versão, não é possível ordenar Arrays de `bool`, `array` ou `object`. A API também não aceita uma função comparadora escrita em Noki.

Quando é bem-sucedido, `sort()` altera o Array e devolve `null`.

## 13. Esvaziar um Array

### `clear()`

Remove todos os elementos, mantendo o tipo declarado do Array.

```noki
numbers = Array("int", [1, 2, 3])
numbers.clear()

println(numbers.empty())
println(numbers.getType())
```

Resultado:

```text
true
int
```

`clear()` devolve `null`.

## 14. Igualdade utilizada nas operações de pesquisa e substituição

A biblioteca utiliza as suas próprias regras de igualdade em `find()`, `count()`, `replace()` e `remove()`. Não é necessário fornecer uma função de comparação.

| Categoria | Regra de igualdade |
|---|---|
| `int` e `float` | É suportada igualdade numérica entre os dois tipos quando o `float` representa exactamente um inteiro. |
| `bool` | Igualdade booleana. |
| `string` | Igualdade exacta do conteúdo da string. |
| `vector` | Igualdade profunda, comparando recursivamente os elementos. |
| `array` | Igualdade estrutural: mesmo tipo de elementos, mesmo tamanho e elementos recursivamente iguais. |
| `object` | Identidade da instância, não igualdade dos campos do objecto. |

Por exemplo, durante uma pesquisa, um inteiro pode corresponder a um `float` com o mesmo valor inteiro. Isto não significa que um `Array<int>` aceite um `float` ao adicionar ou modificar elementos: as verificações do tipo armazenado continuam a ser estritas.

## 15. Referência dos métodos

| Método | Finalidade | Valor devolvido |
|---|---|---|
| `getType()` | Obtém o nome do tipo dos elementos | `string` |
| `size()` | Obtém o número de elementos | `int` |
| `empty()` | Verifica se o Array está vazio | `bool` |
| `get(position)` | Obtém um elemento | Valor do elemento |
| `modify(position, value)` | Substitui um elemento | `null` |
| `find(value)` | Procura a primeira ocorrência | Índice ou `-1` |
| `find(value, from)` | Procura de uma posição até ao fim | Índice ou `-1` |
| `find(value, interval)` | Procura num intervalo | Índice ou `-1` |
| `find(value, from, until)` | Procura num intervalo | Índice ou `-1` |
| `count(value)` | Conta todas as ocorrências | `int` |
| `replace(old, new)` | Substitui todas as ocorrências | Número de substituições (`int`) |
| `replace(old, new, times)` | Substitui até `times` ocorrências | Número de substituições (`int`) |
| `replace(old, new, interval)` | Substitui num intervalo | Número de substituições (`int`) |
| `replace(old, new, from, until)` | Substitui num intervalo | Número de substituições (`int`) |
| `convertto(type)` | Converte o tipo dos elementos | `null` |
| `append(value)` | Adiciona um elemento | `null` |
| `add(value)` | Alias de `append()` | `null` |
| `extend(Array/vector)` | Adiciona todos os elementos da origem | `null` |
| `remove(value, interval)` | Remove ocorrências num intervalo | Número de remoções (`int`) |
| `remove(value, from, until)` | Remove ocorrências num intervalo | Número de remoções (`int`) |
| `pop(position)` | Remove e devolve um elemento | Valor do elemento |
| `pop(from, until)` | Remove e devolve um intervalo | Vector Noki |
| `clear()` | Remove todos os elementos | `null` |
| `sort()` | Ordena os tipos suportados | `null` |

## 16. Limitações da interface actual

Este manual documenta a interface Noki definida em `nokilibs/libnoki/array.noki`, e não todos os métodos declarados na classe C++ subjacente. Em particular, a interface Noki actual **não disponibiliza** `insert()` nem `reserve()`. A existência de um método em C++ não significa que possa ser chamado a partir de Noki; para isso, tem de estar registado ou encaminhado pela interface pública.

Outras limitações actuais:

- `count()` pesquisa todo o Array; a interface Noki não disponibiliza uma versão com intervalo.
- `remove()` exige um intervalo explícito.
- `sort()` não suporta elementos dos tipos `bool`, `array` ou `object`.
- Não é possível passar uma função comparadora Noki a `sort()`.

---

**Ficheiros-fonte consultados:**

- `nokilibs/libnoki/array.noki` — classe Noki pública, construtores, funções auxiliares e sobrecargas dos métodos.
- `nokilibs/libcpp/array/array.hpp` — tipo Array nativo e declarações das operações.
- `nokilibs/libcpp/array/array.cpp` — validação, tratamento de índices/intervalos, igualdade, conversões e comportamento da ordenação.
