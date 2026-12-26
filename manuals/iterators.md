# Noki — Range, `for` e Iteradores

Este manual descreve o sistema de iteração da V2.

## 1. `range()`

`range()` cria um objeto `Range` compacto. Não cria um vetor com todos os números do intervalo.

```noki
range(stop)
range(start, stop)
range(start, stop, step)
```

Exemplos:

```noki
for i in range(5) {
    println(i)
}

for i in range(2, 10, 2) {
    println(i)
}

for i in range(10, 0, -2) {
    println(i)
}
```

O limite final é exclusivo. O incremento predefinido é `1`; o incremento não pode ser `0`. Se o sentido do incremento não permitir alcançar o limite, o intervalo fica vazio.

O objeto `Range` também pode ser guardado e reutilizado:

```noki
numbers = range(2, 10, 2)

println(numbers.size())
println(numbers[0])
println(numbers[-1])
println(6 in numbers)
```

`size()` devolve o número de elementos. A indexação aceita índices negativos. O operador `in` verifica a pertença matematicamente, sem percorrer o intervalo.

`range()` já não recebe um vetor de dois limites. Para percorrer valores explícitos, usa-se diretamente o vetor com `for`.

## 2. `for` sobre vetores e Range

O `for` utiliza o mesmo mecanismo de iteração para os vetores e para `Range`:

```noki
for value in [1, 3, 4, 12] {
    println(value)
}

for value in range(0, 1000000) {
    # O próximo inteiro é calculado quando é pedido.
}
```

A expressão que fornece a sequência é avaliada uma vez. Os vetores mantêm a semântica de cópia por valor existente no Noki. O iterador de Range mantém apenas os parâmetros e a posição atual; não materializa um vetor intermédio.

Quando a expressão é uma variável, atributo ou elemento que referencia uma instância de classe Noki, o `for` obtém uma referência à instância existente. Assim, `__next__()` altera o estado do objeto original, em vez de uma cópia profunda. Se a expressão produzir uma instância temporária (por exemplo, `for value in Counter(5)`), o adaptador de iteração mantém essa instância viva durante a iteração.

O âmbito da variável do `for`, assim como `break`, `continue`, `return` e `exit`, mantém o comportamento dos ciclos já existentes.

## 3. `iter()` e `next()`

`iter(objeto)` obtém um iterador. `next(iterador)` devolve o elemento seguinte. Para iteradores já existentes, `iter(iterator)` preserva o mesmo estado de iteração. Para instâncias Noki que implementam `__iter__()`, `iter(objeto)` invoca o método na instância original quando o argumento é uma variável/atributo existente.

```noki
iterator = iter(range(3))

println(next(iterator))
println(next(iterator))
println(next(iterator))
println(next(iterator))
```

O resultado é `0`, `1`, `2` e depois `null`.

Um iterador mantém o seu estado entre chamadas. `iter(iterator)` devolve acesso ao mesmo estado de iteração, e um `for` sobre um iterador já iniciado retoma a partir da posição atual:

```noki
iterator = iter(range(4))

println(next(iterator))

for value in iterator {
    println(value)
}
```

A atribuição de um iterador a outra variável continua a respeitar a semântica de cópia de `RuntimeValue`; nesse caso, o estado do iterador é clonado. Para partilhar o mesmo estado, usa `iter(iterator)`.

## 4. Iteradores personalizados

Uma classe Noki pode implementar o protocolo com dois métodos públicos:

- `__iter__()` devolve o iterador. Pode devolver `this` ou outro objeto iterador.
- `__next__()` devolve o próximo elemento ou `null` quando termina.

Exemplo de um iterador que é a própria instância:

```noki
class Counter {
    int : current = 0
    int : limit = 0

    func init(n) {
        this.limit = n
    }

    func __iter__() {
        return this
    }

    func __next__() {
        if this.current >= this.limit {
            return null
        }

        result = this.current
        this.current += 1
        return result
    }
}

for value in Counter(5) {
    println(value)
}
```

`__iter__()` também pode devolver um iterador nativo:

```noki
class RangeSource {
    int : limit = 0

    func init(n) {
        this.limit = n
    }

    func __iter__() {
        return iter(range(this.limit))
    }
}
```

O objeto devolvido por `__iter__()` tem de ser um iterador válido: um iterador nativo ou uma instância Noki que implemente `__next__()` sem argumentos.

## 5. `this` e identidade de objetos

`this` é uma expressão válida dentro de métodos de instâncias Noki, incluindo o método `init`. Refere-se à instância que está a executar o método, sem criar uma cópia dessa instância.

```noki
class Player {
    int : score = 0

    func add(points) {
        this.score += points
    }

    func getSelf() {
        return this
    }
}

player = Player()
player.add(10)

samePlayer = player.getSelf()
samePlayer.score = 20
println(player.score)
```

As referências a objetos são não proprietárias. O runtime usa o `RuntimeObjectInstanceID` existente e o `RuntimeObjectManager` para resolver a instância. A referência não prolonga a vida do objeto: usar uma referência depois de a instância ter sido destruída produz um erro de runtime, em vez de aceder a memória inválida.

## 6. Fim da iteração

`null` é o marcador de fim do protocolo. `0`, `false` e `""` são valores normais e não terminam a iteração.

Depois de um iterador devolver `null`, fica esgotado: chamadas seguintes continuam a devolver `null`.

Como `null` está reservado para este fim, um `null` encontrado num vetor também termina a iteração nesse ponto:

```noki
for value in [1, null, 3] {
    println(value)
}
```

Neste exemplo, só é impresso `1`.

## 7. Limites desta versão

Na V2, o protocolo suporta vetores, `Range` e classes Noki personalizadas. Strings e dicionários ainda não têm iteradores nativos. O protocolo não introduz closures, lambdas ou alterações gerais à semântica de cópia dos objetos.

---

# Noki — Range, `for` and Iterators (English)

## `range()`

`range()` returns a compact `Range` object rather than building a vector of all values.

```noki
range(stop)
range(start, stop)
range(start, stop, step)
```

The end value is exclusive. The default step is `1`; a step of `0` is an error. `Range` supports `.size()`, positive and negative indexing, and integer membership through `in`.

To iterate over an explicit sequence, use a vector directly:

```noki
for value in [1, 3, 4, 12] {
    println(value)
}
```

## `iter()` and `next()`

`iter(value)` obtains an iterator and `next(iterator)` returns the next value. The names `iter` and `next` are reserved for these intrinsic operations. `null` marks the end. Iterator state persists across calls. `iter(iterator)` and a `for` loop over an existing iterator preserve its current state. When a Noki class instance is supplied through an existing variable/attribute, its original identity is preserved while `__iter__()` is called; temporary instances are kept alive by the adapter.

## Custom iterators

A Noki class implements public, zero-argument `__iter__()` and `__next__()` methods. `__iter__()` returns `this`, another Noki iterator, or a native iterator. `__next__()` returns the next value or `null` when finished.

## `this`

`this` refers to the current Noki class instance without cloning it. References are non-owning and are validated through the existing `RuntimeObjectInstanceID` / `RuntimeObjectManager` registry.

## End marker

`null` is reserved for end-of-iteration. Therefore, a `null` element in a vector terminates its iterator at that point. Once an iterator returns `null`, it remains exhausted.
