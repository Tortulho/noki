# Function References — Noki V2

## 1. Purpose

A function reference allows a function call to be stored for later execution without executing the function when the reference is created. The same mechanism supports partial application: some arguments are bound in advance, while the remaining arguments are provided when the reference is invoked.

The implementation uses the internal `FunctionRef` object, derived from `RuntimeObject`. It does not introduce an alternative to the `RuntimeValue` variant or copy the original function definition.

## 2. Creating a Reference

The public syntax is `ref(call)`. The argument passed to `ref` must be a function call expression:

```noki
func multiply(int: a, int: b) {
    return a * b
}

callback = ref(multiply())

// The function has not been executed yet.
say(callback(6, 7))
```

`ref` is handled as a special form by the interpreter. The interpreter examines the call expression in the AST before evaluating the target call. Therefore, `multiply()` is not executed when the reference is created.

`ref()` requires exactly one call expression. It is not a lexer keyword.

## 3. Partial Application

Arguments written inside `ref(...)` are evaluated once, when the reference is created, and bound to the corresponding parameters by position:

```noki
func add3(int: a, int: b, int: c) {
    return a + b + c
}

add10 = ref(add3(10))
add10and5 = ref(add10(5))

say(add10(20, 30))          // 60
say(add10and5(7))           // 22
say(ref(add3(10, 5, 2))())  // 17
```

A reference can be partially applied across multiple stages. When invoked, the number of supplied arguments must exactly match the number of parameters that have not yet been bound.

Bound arguments are evaluated when the reference is created, not when it is subsequently invoked. The function body is executed only when the reference itself is called.

## 4. Passing, Returning, and Storing References

A reference can be passed as an argument, returned by a function, copied into another variable, stored in a class field, or placed inside a vector:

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

Parameters declared as `func: name` accept `FunctionRef` values. The same annotation is available for function parameters, method parameters, and class fields. A function field without an initial value starts as `null`.

## 5. Native Functions and Modules

References can be created for named Noki functions, Noki functions qualified through imported modules, and global native functions that use the `BuiltinFunc` interface:

```noki
printer = ref(print())
printer("message")

import refmodule
moduleCallback = ref(refmodule.addTo(40))
say(moduleCallback(2))
```

Native functions are invoked through their original `BuiltinFunc` entry. The implementation does not copy or recreate the builtin.

Mutable native functions using the `BuiltinMutFunc` interface are not currently supported as `ref` targets.

## 6. `mut` Parameters

A `mut` parameter can be supplied when a reference is invoked, provided that the argument is a valid lvalue:

```noki
func increment(mut int: value) {
    value += 1
}

callback = ref(increment())
number = 4
callback(number)
say(number) // 5
```

Arguments cannot be bound in advance to `mut` parameters inside `ref(...)`. The reference does not store pointers to the caller's local variables, preventing dangling references.

## 7. Identity, Copying, and Lifetime

`FunctionRef` stores a non-owning identifier for the Noki function definition, or the name of a supported native function, together with the values of any previously bound arguments.

Copying a `RuntimeValue` containing a `FunctionRef` clones only the wrapper and its bound arguments. It does not clone the `NokiFunction` definition, the AST body, or the function parameters.

Noki function definitions remain owned by their respective `Environment`. The `FunctionRegistry` is non-owning: it associates an identifier with a pointer to the function and its owning environment. When that environment is destroyed, the identifier is removed from the registry. Any subsequent attempt to invoke that reference produces a controlled runtime error.

This implementation does not provide closures. A reference to a local function does not automatically capture the lexical environment in which it was declared. Local functions are no longer available once their owning environment has been destroyed.

## 8. Current Limitations

The following features are not yet supported:

- Closures and automatic capture of local variables;
- Lambdas or anonymous functions;
- References to instance-bound methods (`instance.method` as a `ref` target);
- Native object methods registered as type methods;
- Mutable builtins (`BuiltinMutFunc`);
- Early binding of `mut` parameters;
- Named arguments, parameter reordering, or partial application by parameter name.

Partial application always binds positional arguments according to the order of the function signature.

At the beginning of a call, the interpreter saves the function handle and its bound arguments before evaluating the remaining arguments. This ensures that an argument expression can reassign the variable holding the callback without invalidating the call that has already started.
