# Exceptions

Kir supports exception handling with `throw`, `try`, `catch`, and `finally`.

An exception is an object. The type checker requires an accessible class named `Exception`; thrown objects and typed catch clauses must use `Exception` or one of its subclasses.

## Throwing an exception

Use `throw` followed by an exception object.

```kir
class Exception {
    Exception() {}
}

fun fail() {
    throw new Exception()
}
```

The expression after `throw` must be a non-null object whose class is `Exception` or a subclass of it. Primitive values, arrays, nullable objects, and `null` cannot be thrown.

The `Exception` class must be declared or imported and accessible to the code that throws the value.

## Catching an exception

Put the code that may throw inside a `try` block. Add one or more `catch` clauses to handle exceptions.

```kir
imp "kir/io/println"

class Exception {
    Exception() {}
}

fun main() {
    try {
        throw new Exception()
    } catch error: Exception {
        println("An exception was caught")
    }
}
```

A catch clause declares a variable that refers to the caught exception. You can write its type explicitly:

```kir
catch error: Exception {
    println("An exception was caught")
}
```

Or omit the type:

```kir
catch error {
    println("An exception was caught")
}
```

An untyped catch handles any exception accepted by the current exception model. Its variable has type `Exception`.

## Catching a subclass

A typed catch clause can name a class that extends `Exception`.

```kir
imp "kir/io/println"

class Exception {
    Exception() {}
}

class FileException: Exception {
    FileException() {}
}

fun main() {
    try {
        throw new FileException()
    } catch error: FileException {
        println("File operation failed")
    } catch error: Exception {
        println("Another exception occurred")
    }
}
```

Put more specific catch clauses before broader ones. A catch clause that cannot be reached because an earlier clause already handles its type is rejected by the type checker. An untyped catch must be the last catch clause.

## The `finally` block

A `finally` block can follow the catch clauses. It is intended for code that must run as part of leaving the `try` statement, whether or not a catch clause handles the exception.

```kir
imp "kir/io/println"

class Exception {
    Exception() {}
}

fun main() {
    try {
        println("Working")
    } finally {
        println("Cleanup")
    }
}
```

A `try` statement must contain at least one `catch` clause or a `finally` block. It can contain both.

## Syntax

The general form is:

```kir
try {
    # Statements that may throw.
} catch error {
    # Handle an exception.
} catch specific: SomeException {
    # Handle a particular exception type.
} finally {
    # Cleanup code.
}
```

Each `catch` clause introduces its own variable, which is available inside that clause's body.

## Type-checking rules

The compiler checks exception types before producing bytecode:

- `throw` requires a non-null object.
- The thrown object's class must be `Exception` or inherit from it.
- A typed `catch` must name a non-null class that inherits from `Exception`.
- Catch clauses that are unreachable because of an earlier broader clause are rejected.
- An untyped catch must come after typed catches.
- A `try` statement needs at least one `catch` or `finally` block.

These checks require the `Exception` class to be accessible in the module being compiled.
