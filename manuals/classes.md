# Noki — Classes

# ENG version

A class groups fields (data) and methods (behavior) under a single
name. Noki classes support access control, nested classes, single
inheritance, method overloading, and class-typed fields and
parameters.

## 1. Declaring a class

```noki
class Person
{
    public:
    string : name
    int : age

    func init(n, a)
    {
        name = n
        age = a
    }

    func greet()
    {
        println("Hello, my name is ", name)
    }
}
```

`init` is the constructor. It runs automatically when the class is
instantiated:

```noki
p = Person("Ana", 30)
p.greet()
println(p.age)
```

Output:

```text
Hello, my name is Ana
30
```

Every field has a safe default value for its type, even before
`init` runs: `0` for `int`, `0.0` for `float`, `false` for `bool`,
an empty string for `string`, an empty vector for `vector`, and
`null` for a field whose type is a class (see section 8).

## 2. Access control

A field or method can be `public`, `private`, or `protected`.
Members are `public` by default, until a label changes that for the
members that follow it:

```noki
class Account
{
    private:
    int : balance = 0

    public:
    func init(initial)
    {
        balance = initial
    }

    func deposit(amount)
    {
        balance = balance + amount
    }

    func getBalance()
    {
        return balance
    }
}

a = Account(100)
a.deposit(50)
println(a.getBalance())
```

Output:

```text
150
```

`balance` cannot be read or written from outside the class:

```noki
println(a.balance)
```

```text
RUNTIME ERROR: Access denied to field 'balance'.
```

`private` means only the class that declares the member can access
it. `protected` means the declaring class and any of its subclasses
can access it (see section 4). `public` means anyone can access it.

## 3. Nested classes

A class can declare another class inside it:

```noki
class Library
{
    public:
    class Book
    {
        public:
        string : title

        func init(t)
        {
            title = t
        }
    }

    func init() { }
}

b = Library.Book("Noki Manual")
println(b.title)
```

Output:

```text
Noki Manual
```

A nested class follows the same access rules as any other member: a
`private` nested class can only be instantiated from inside the
class that declares it.

## 4. Inheritance

A class can derive from another with `: BaseClassName`:

```noki
class Animal
{
    public:
    string : name

    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        println(name, " barks")
    }
}

d = Dog("Rex")
d.speak()
```

Output:

```text
Rex barks
```

`Dog` inherits `name` and `init` from `Animal`, and overrides
`speak`.

### `init` in a derived class

The `: default(...)` clause after the parameter list calls the
base class's `init` with the given arguments. It must be the first
thing a derived class's `init` does, so it is always written right
after the parameter list, before the body:

```noki
func init(n) : default(n)
{
    // runs after Animal's init(n) has already run
}
```

If a derived class does not declare `init` at all, it automatically
gets one with no parameters that just calls `default()`. This only
works if the base class can be constructed with no arguments:

```noki
class Animal
{
    public:
    string : name = "unnamed"

    func init() { }

    func identify()
    {
        println("I am ", name)
    }
}

class Cat : Animal
{
}

c = Cat()
c.identify()
```

Output:

```text
I am unnamed
```

If the base class's `init` requires arguments, a derived class
without its own `init` cannot be constructed at all, because the
automatic `init()` would call `default()` with zero arguments,
which would not match the base's `init`.

### `protected` across inheritance

A `protected` field or method, unlike `private`, is also visible to
subclasses:

```noki
class Animal
{
    protected:
    int : legs = 4

    public:
    func init() { }
}

class Spider : Animal
{
    func init()
    {
        super.legs = 8
    }

    func report()
    {
        println("legs=", legs)
    }
}

s = Spider()
s.report()
```

Output:

```text
legs=8
```

## 5. Method overloading

Two methods can share a name if their parameter types are
different. The parameter's mode (`mut`/`const`/plain) does not
count toward this — only the types do, so two declarations that
only differ by mode are rejected as duplicates:

```noki
class Calculator
{
    public:
    func init() { }

    func add(int : a, int : b)
    {
        return a + b
    }

    func add(string : a, string : b)
    {
        return a + b
    }
}

calc = Calculator()
println(calc.add(2, 3))
println(calc.add("foo", "bar"))
```

Output:

```text
5
foobar
```

Overloading also works across inheritance. If a derived class
declares a method with the same name but a *different* signature
from one in the base class, both stay available — the derived
class's version does not hide the base class's version for other
code that still calls it with the original signature:

```noki
class A
{
    public:
    func init() { }

    func speak()
    {
        println("A.speak")
    }

    func talk()
    {
        speak()
    }
}

class B : A
{
    func speak(int : x)
    {
        println("B.speak ", x)
    }
}

b = B()
b.speak(5)
b.talk()
```

Output:

```text
B.speak 5
A.speak
```

`talk`, declared in `A`, still finds `A`'s zero-argument `speak`,
because `B`'s `speak(int)` is a different overload, not a
replacement for it. If, instead, the derived class declares a
method with the *same* signature as the base class, that is an
override: the derived class's version replaces the base class's
version for every caller.

If a call could match more than one overload equally well, Noki
raises an explicit error instead of guessing:

```text
RUNTIME ERROR: Ambiguous overload of '<method>' in Noki class.
```

## 6. `super`

Inside a method, `super` refers to the base class of whichever
class declared the method that is currently running — not
necessarily the instance's own class. This matters for chains of
three or more classes: each `super` call always goes exactly one
level up from where it is written, never to the instance's actual
class, so there is no risk of calling the same method again and
looping forever.

### `super.method(...)`

Calls the base class's version of a method:

```noki
class Animal
{
    public:
    string : name

    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        super.speak()
        println(name, " also barks")
    }
}

d = Dog("Rex")
d.speak()
```

Output:

```text
Rex makes a sound
Rex also barks
```

`super.init(...)` is not allowed; use the `: default(...)` clause
in the `init` header instead (see section 4).

### `super.field`

Reads or writes a field exactly as `field` would, but only when the
field is actually declared by an ancestor of the class that is
running. It is mostly useful to make the intent explicit, or to
write to a field from `init` before the field's own access rules
would otherwise allow it from outside. In section 4's `Spider`
example, `super.legs = 8` writes to `legs`, which `Spider` inherits
from `Animal`.

## 7. Class types for fields and parameters

A field or a parameter can be declared with the name of a class as
its type, instead of `int`, `string`, and so on. It then accepts an
instance of that class, or of any class derived from it:

```noki
class Animal
{
    public:
    string : name

    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        println(name, " barks")
    }
}

class Zoo
{
    public:
    Animal : resident

    func init() { }
}

z = Zoo()
println(isNull(z.resident))

z.resident = Dog("Rex")
z.resident.speak()
```

Output:

```text
true
Rex barks
```

`resident.speak()` runs `Dog`'s `speak`, not `Animal`'s: the method
that runs always depends on the actual object stored in the field,
not on the field's declared type.

A field of a class type that has no explicit initializer starts as
`null`, for safety — use the builtin `isNull(...)` to check for it.
Assigning a value whose class is unrelated to the declared type is
rejected:

```noki
class Car
{
    public:
    func init() { }
}

z.resident = Car()
```

```text
RUNTIME ERROR: Assignment type mismatch for Noki field 'resident'.
```

The same rule applies to parameters, including in plain Noki
functions, not only methods:

```noki
func presentAnimal(Animal : a)
{
    println("presenting:")
    a.speak()
}

presentAnimal(Animal("Generic"))
presentAnimal(Dog("Rex"))
```

Output:

```text
presenting:
Generic makes a sound
presenting:
Rex barks
```

## 8. Known limitations

- A class type must be visible in the same module where the field
  or parameter is declared. A type qualified by module name (for
  example `lib.Animal`) is not supported.
- When two overloads both accept a value because of inheritance
  (for example `f(Animal : a)` and `f(Dog : a)`, called with a
  `Dog`), Noki does not pick the more specific one automatically —
  it raises `Ambiguous overload` instead. Declare only one of the
  two if this happens.

## 9. Complete example

```noki
class Animal
{
    protected:
    string : name
    int : legs = 4

    public:
    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }

    func describe()
    {
        println(name, " has ", legs, " legs")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        super.speak()
        println(name, " barks too")
    }
}

class Spider : Animal
{
    func init(n) : default(n)
    {
        super.legs = 8
    }
}

class Zoo
{
    public:
    Animal : resident

    func init() { }

    func show()
    {
        if (isNull(resident))
        {
            println("the zoo is empty")
        }
        else
        {
            resident.speak()
            resident.describe()
        }
    }
}

z = Zoo()
z.show()

z.resident = Dog("Rex")
z.show()

z.resident = Spider("Boris")
z.show()
```

Output:

```text
the zoo is empty
Rex makes a sound
Rex barks too
Rex has 4 legs
Boris makes a sound
Boris has 8 legs
```

## 10. Summary

```text
class Name { ... }        declaration
class Name : Base { ... } inheritance
init                       constructor
: default(...)             calls the base class's init (init only)
super.method(...)          calls the base class's method
super.field                reads/writes an inherited field
public / private / protected
Type : name                field or parameter of class type Type
```


# PT version

Uma classe agrupa campos (dados) e métodos (comportamento) sob um
único nome. As classes em Noki suportam controlo de acesso, classes
aninhadas, herança simples, sobrecarga de métodos e campos e
parâmetros com um tipo de classe.

## 1. Declarar uma classe

```noki
class Person
{
    public:
    string : name
    int : age

    func init(n, a)
    {
        name = n
        age = a
    }

    func greet()
    {
        println("Hello, my name is ", name)
    }
}
```

`init` é o construtor. Corre automaticamente quando a classe é
instanciada:

```noki
p = Person("Ana", 30)
p.greet()
println(p.age)
```

Resultado:

```text
Hello, my name is Ana
30
```

Todo o campo tem um valor por omissão seguro para o seu tipo, mesmo
antes de `init` correr: `0` para `int`, `0.0` para `float`, `false`
para `bool`, uma string vazia para `string`, um vector vazio para
`vector`, e `null` para um campo cujo tipo é uma classe (ver
secção 8).

## 2. Controlo de acesso

Um campo ou método pode ser `public`, `private` ou `protected`. Os
membros são `public` por omissão, até um destes rótulos mudar isso
para os membros que se seguem:

```noki
class Account
{
    private:
    int : balance = 0

    public:
    func init(initial)
    {
        balance = initial
    }

    func deposit(amount)
    {
        balance = balance + amount
    }

    func getBalance()
    {
        return balance
    }
}

a = Account(100)
a.deposit(50)
println(a.getBalance())
```

Resultado:

```text
150
```

`balance` não pode ser lido nem escrito de fora da classe:

```noki
println(a.balance)
```

```text
RUNTIME ERROR: Access denied to field 'balance'.
```

`private` significa que só a classe que declara o membro lhe pode
aceder. `protected` significa que a classe que o declara e
quaisquer subclasses lhe podem aceder (ver secção 4). `public`
significa que qualquer código lhe pode aceder.

## 3. Classes aninhadas

Uma classe pode declarar outra classe dentro de si:

```noki
class Library
{
    public:
    class Book
    {
        public:
        string : title

        func init(t)
        {
            title = t
        }
    }

    func init() { }
}

b = Library.Book("Noki Manual")
println(b.title)
```

Resultado:

```text
Noki Manual
```

Uma classe aninhada segue as mesmas regras de acesso que qualquer
outro membro: uma classe aninhada `private` só pode ser instanciada
a partir de dentro da classe que a declara.

## 4. Herança

Uma classe pode derivar de outra com `: NomeDaClasseBase`:

```noki
class Animal
{
    public:
    string : name

    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        println(name, " barks")
    }
}

d = Dog("Rex")
d.speak()
```

Resultado:

```text
Rex barks
```

`Dog` herda `name` e `init` de `Animal`, e sobrescreve `speak`.

### `init` numa classe derivada

A cláusula `: default(...)` depois da lista de parâmetros chama o
`init` da classe base com os argumentos indicados. Tem de ser
sempre a primeira coisa que o `init` de uma classe derivada faz,
por isso escreve-se logo a seguir à lista de parâmetros, antes do
corpo:

```noki
func init(n) : default(n)
{
    // corre depois de o init(n) de Animal já ter corrido
}
```

Se uma classe derivada não declarar nenhum `init`, recebe
automaticamente um sem parâmetros que apenas chama `default()`.
Isto só funciona se a classe base puder ser construída sem
argumentos:

```noki
class Animal
{
    public:
    string : name = "unnamed"

    func init() { }

    func identify()
    {
        println("I am ", name)
    }
}

class Cat : Animal
{
}

c = Cat()
c.identify()
```

Resultado:

```text
I am unnamed
```

Se o `init` da classe base exigir argumentos, uma classe derivada
sem `init` próprio não pode ser construída de todo, porque o
`init()` automático chamaria `default()` sem argumentos, o que não
corresponde ao `init` da base.

### `protected` ao longo da herança

Um campo ou método `protected`, ao contrário de `private`, também é
visível às subclasses:

```noki
class Animal
{
    protected:
    int : legs = 4

    public:
    func init() { }
}

class Spider : Animal
{
    func init()
    {
        super.legs = 8
    }

    func report()
    {
        println("legs=", legs)
    }
}

s = Spider()
s.report()
```

Resultado:

```text
legs=8
```

## 5. Sobrecarga de métodos

Dois métodos podem partilhar o mesmo nome se os tipos dos seus
parâmetros forem diferentes. O modo do parâmetro (`mut`/`const`/
normal) não conta para isto — só os tipos contam, por isso duas
declarações que só diferem no modo são rejeitadas como duplicadas:

```noki
class Calculator
{
    public:
    func init() { }

    func add(int : a, int : b)
    {
        return a + b
    }

    func add(string : a, string : b)
    {
        return a + b
    }
}

calc = Calculator()
println(calc.add(2, 3))
println(calc.add("foo", "bar"))
```

Resultado:

```text
5
foobar
```

A sobrecarga também funciona ao longo da herança. Se uma classe
derivada declarar um método com o mesmo nome mas uma assinatura
*diferente* da de um método da classe base, as duas ficam
disponíveis — a versão da classe derivada não esconde a da classe
base para outro código que continue a chamá-la com a assinatura
original:

```noki
class A
{
    public:
    func init() { }

    func speak()
    {
        println("A.speak")
    }

    func talk()
    {
        speak()
    }
}

class B : A
{
    func speak(int : x)
    {
        println("B.speak ", x)
    }
}

b = B()
b.speak(5)
b.talk()
```

Resultado:

```text
B.speak 5
A.speak
```

`talk`, declarado em `A`, continua a encontrar o `speak` sem
argumentos de `A`, porque o `speak(int)` de `B` é outra sobrecarga,
não uma substituição dele. Se, em vez disso, a classe derivada
declarar um método com a *mesma* assinatura da classe base, isso é
uma sobrescrita: a versão da classe derivada substitui a da classe
base para todos os chamadores.

Se uma chamada puder corresponder a mais do que uma sobrecarga
igualmente bem, o Noki lança um erro explícito em vez de adivinhar:

```text
RUNTIME ERROR: Ambiguous overload of '<metodo>' in Noki class.
```

## 6. `super`

Dentro de um método, `super` refere-se à classe base da classe que
declarou o método que está a correr — não necessariamente a classe
real da instância. Isto é importante em cadeias de três ou mais
classes: cada chamada a `super` sobe sempre exactamente um nível a
partir de onde está escrita, nunca para a classe real da instância,
por isso não há risco de voltar a chamar o mesmo método e entrar em
ciclo para sempre.

### `super.metodo(...)`

Chama a versão de um método na classe base:

```noki
class Animal
{
    public:
    string : name

    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        super.speak()
        println(name, " also barks")
    }
}

d = Dog("Rex")
d.speak()
```

Resultado:

```text
Rex makes a sound
Rex also barks
```

`super.init(...)` não é permitido; usa a cláusula `: default(...)`
no cabeçalho do `init` em vez disso (ver secção 4).

### `super.campo`

Lê ou escreve um campo exactamente como `campo` o faria, mas só
quando o campo é de facto declarado por um ancestral da classe que
está a correr. É sobretudo útil para tornar a intenção explícita,
ou para escrever num campo a partir do `init` antes de as próprias
regras de acesso do campo o permitirem de outra forma vindas de
fora. No exemplo de `Spider` da secção 4, `super.legs = 8` escreve
em `legs`, que `Spider` herda de `Animal`.

## 7. Tipos de classe em campos e parâmetros

Um campo ou um parâmetro pode ser declarado com o nome de uma
classe como tipo, em vez de `int`, `string`, etc. Passa então a
aceitar uma instância dessa classe, ou de qualquer classe que
derive dela:

```noki
class Animal
{
    public:
    string : name

    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        println(name, " barks")
    }
}

class Zoo
{
    public:
    Animal : resident

    func init() { }
}

z = Zoo()
println(isNull(z.resident))

z.resident = Dog("Rex")
z.resident.speak()
```

Resultado:

```text
true
Rex barks
```

`resident.speak()` corre o `speak` de `Dog`, não o de `Animal`: o
método que corre depende sempre do objecto real guardado no campo,
não do tipo declarado do campo.

Um campo de tipo de classe sem inicializador explícito começa a
`null`, por segurança — usa a função `isNull(...)` para o
verificar. Atribuir um valor cuja classe não tem relação com o tipo
declarado é rejeitado:

```noki
class Car
{
    public:
    func init() { }
}

z.resident = Car()
```

```text
RUNTIME ERROR: Assignment type mismatch for Noki field 'resident'.
```

A mesma regra aplica-se a parâmetros, incluindo em funções Noki
livres, não só em métodos:

```noki
func presentAnimal(Animal : a)
{
    println("presenting:")
    a.speak()
}

presentAnimal(Animal("Generic"))
presentAnimal(Dog("Rex"))
```

Resultado:

```text
presenting:
Generic makes a sound
presenting:
Rex barks
```

## 8. Limitações conhecidas

- Um tipo de classe tem de estar visível no mesmo módulo onde o
  campo ou o parâmetro é declarado. Um tipo qualificado pelo nome
  do módulo (por exemplo `lib.Animal`) não é suportado.
- Quando duas sobrecargas aceitam ambas um valor por causa da
  herança (por exemplo `f(Animal : a)` e `f(Dog : a)`, chamadas com
  um `Dog`), o Noki não escolhe automaticamente a mais específica —
  lança `Ambiguous overload`. Nesse caso, declara só uma das duas.

## 9. Exemplo completo

```noki
class Animal
{
    protected:
    string : name
    int : legs = 4

    public:
    func init(n)
    {
        name = n
    }

    func speak()
    {
        println(name, " makes a sound")
    }

    func describe()
    {
        println(name, " has ", legs, " legs")
    }
}

class Dog : Animal
{
    func init(n) : default(n)
    {
    }

    func speak()
    {
        super.speak()
        println(name, " barks too")
    }
}

class Spider : Animal
{
    func init(n) : default(n)
    {
        super.legs = 8
    }
}

class Zoo
{
    public:
    Animal : resident

    func init() { }

    func show()
    {
        if (isNull(resident))
        {
            println("the zoo is empty")
        }
        else
        {
            resident.speak()
            resident.describe()
        }
    }
}

z = Zoo()
z.show()

z.resident = Dog("Rex")
z.show()

z.resident = Spider("Boris")
z.show()
```

Resultado:

```text
the zoo is empty
Rex makes a sound
Rex barks too
Rex has 4 legs
Boris makes a sound
Boris has 8 legs
```

## 10. Resumo

```text
class Nome { ... }         declaracao
class Nome : Base { ... }  heranca
init                        construtor
: default(...)              chama o init da classe base (so em init)
super.metodo(...)           chama o metodo da classe base
super.campo                 le/escreve um campo herdado
public / private / protected
Tipo : nome                 campo ou parametro do tipo de classe Tipo
```
