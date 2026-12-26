# Referências para funções — Noki V2

## 1. Objetivo

Uma referência para função permite guardar uma chamada para execução posterior, sem executar a função no momento em que a referência é criada. O mesmo mecanismo permite aplicação parcial: alguns argumentos são associados antecipadamente e os restantes são fornecidos quando a referência é chamada.

A implementação utiliza o objeto interno `FunctionRef`, derivado de `RuntimeObject`. Não introduz uma alternativa à variante de `RuntimeValue` nem copia a definição original da função.

## 2. Criar uma referência

A forma pública é `ref(call)`. O argumento de `ref` tem de ser uma expressão de chamada de função:

```noki
func multiply(int: a, int: b) {
    return a * b
}

callback = ref(multiply())

// A função ainda não foi executada.
say(callback(6, 7))
```

`ref` é tratado como uma forma especial pelo interpretador. O interpretador examina a AST da chamada antes de avaliar a chamada-alvo; por isso, `multiply()` não é executada durante a criação da referência.

`ref()` exige exatamente uma expressão de chamada. Não é uma keyword do lexer.

## 3. Aplicação parcial

Os argumentos escritos dentro de `ref(...)` são avaliados uma vez, no momento em que a referência é criada, e ficam associados pela ordem dos parâmetros:

```noki
func add3(int: a, int: b, int: c) {
    return a + b + c
}

add10 = ref(add3(10))
add10and5 = ref(add10(5))

say(add10(20, 30))       // 60
say(add10and5(7))        // 22
say(ref(add3(10, 5, 2))()) // 17
```

A referência pode ser parcialmente preenchida em várias etapas. Quando é chamada, o número de argumentos fornecidos tem de corresponder exatamente ao número de parâmetros ainda não associados.

A avaliação dos argumentos associados acontece na criação da referência, não na chamada posterior. A execução do corpo da função acontece apenas quando a referência é chamada.

## 4. Passar, devolver e guardar referências

Uma referência pode ser passada como argumento, devolvida por uma função, copiada para outra variável, guardada num campo de classe ou num elemento de vetor:

```noki
func apply(func: callback, int: value) {
    return callback(value)
}

func multiply(int: a, int: b) {
    return a * b
}

callback = ref(multiply(9))
say(apply(callback, 4))

class CallbackBox {
    func: callback

    func init(func: cb) {
        callback = cb
    }
}

box = CallbackBox(ref(multiply()))
say(box.callback(6, 2))

callbacks = [ref(multiply())]
say(callbacks[0](6, 2))
```

Os parâmetros declarados como `func: nome` aceitam valores `FunctionRef`. A mesma anotação está disponível em parâmetros de funções, parâmetros de métodos e campos de classes. Um campo de função sem valor inicial começa em `null`.

## 5. Funções nativas e módulos

Podem ser criadas referências para funções Noki nomeadas, funções Noki qualificadas por módulo importado e funções nativas globais que usam a interface `BuiltinFunc`:

```noki
printer = ref(print())
printer("mensagem")

import refmodule
moduleCallback = ref(refmodule.addTo(40))
say(moduleCallback(2))
```

As funções nativas são invocadas através da entrada `BuiltinFunc` original. A implementação não copia nem recria o builtin.

Funções nativas mutáveis que usam a interface `BuiltinMutFunc` não são atualmente suportadas como alvo de `ref`.

## 6. Parâmetros `mut`

Um parâmetro `mut` pode ser fornecido quando a referência é invocada, desde que o argumento seja um lvalue válido:

```noki
func increment(mut int: value) {
    value += 1
}

callback = ref(increment())
number = 4
callback(number)
say(number) // 5
```

Não é permitido associar antecipadamente um argumento a um parâmetro `mut` dentro de `ref(...)`. A referência não guarda ponteiros para variáveis locais do chamador, evitando referências pendentes.

## 7. Identidade, cópia e vida útil

`FunctionRef` guarda um identificador não proprietário da definição Noki, ou o nome de uma função nativa suportada, e os valores dos argumentos já associados.

Copiar um `RuntimeValue` que contém `FunctionRef` clona apenas o wrapper e os argumentos associados. Não clona a definição `NokiFunction`, o corpo AST ou os parâmetros da função.

As definições Noki continuam a pertencer ao respetivo `Environment`. O `FunctionRegistry` é não proprietário: associa um identificador a um ponteiro para a função e ao ambiente proprietário. Quando esse ambiente é destruído, o identificador é removido do registo. Uma tentativa posterior de invocar essa referência produz um erro de runtime controlado.

Isto não implementa closures. Uma referência para uma função local não captura automaticamente o ambiente lexical onde foi declarada. As funções locais deixam de estar disponíveis quando o ambiente proprietário termina.

## 8. Limitações desta versão

Ainda não são suportados:

- closures e captura automática de variáveis locais;
- lambdas ou funções anónimas;
- referências a métodos associados a uma instância (`instance.method` como alvo de `ref`);
- métodos de objetos nativos registados como métodos de tipo;
- builtins mutáveis (`BuiltinMutFunc`);
- captura antecipada de parâmetros `mut`;
- argumentos nomeados, reordenação de parâmetros ou aplicação parcial por nome.

A aplicação parcial associa sempre argumentos posicionais pela ordem da assinatura. No início de uma chamada, o interpretador guarda o handle e os argumentos associados antes de avaliar os argumentos restantes; assim, uma expressão de argumento pode reatribuir a variável que continha o callback sem invalidar a chamada já iniciada.

## 9. Testes

A partir da raiz do projeto, depois de compilar:

```sh
make optimized
sh tests/function_refs/run.sh ./nokifer
```

O script testa criação diferida, aplicação parcial e encadeada, cópia de referências (incluindo dentro de classes e vetores), chamadas de builtins, parâmetros `func`, campos e elementos de vetores, chamadas imediatas, referências devolvidas por funções, referências de módulos, reatribuição do callback durante a avaliação dos argumentos, argumentos `mut` no momento da chamada e erros esperados.
