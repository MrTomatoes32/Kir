# Modules

Modules let you organize a Kir program across multiple source files. They help separate related functions, classes, enums, and other declarations into reusable parts.

In Kir, you can import another module using the `imp` keyword. Imports can also use an optional alias.

## Creating a Module

A module is a Kir source file.

For example, create a file named `greetings.kir`:

```kir
pub fun greet() {
    println("Hello from greetings!")
}
```

The `pub` keyword makes `greet` accessible from other modules. Declarations are private by default.

## Importing a Module

Use `imp` followed by a quoted module path to import another module.

For example, with this project structure:

```text
project/
├── main.kir
└── greetings.kir
```

The `main.kir` file can import and use the public function from `greetings.kir`:

```kir
imp "greetings"

fun main() {
    greet()
}
```

Output:

```text
Hello from greetings!
```

The `.kir` extension can be omitted from the import path.

Kir also supports importing compiled `.bkir` modules. The compiler resolves imports against the available source and binary module graphs.

## Module Paths

Module paths use forward slashes (`/`) to separate directories.

For example, with this project structure:

```text
project/
├── main.kir
└── utils/
    └── messages.kir
```

You can import `messages.kir` using:

```kir
imp "utils/messages"
```

The file extension is optional.

Use the module's path without the `.kir` or `.bkir` extension.

## Import Aliases

You can assign an alias to an imported module using `as`.

```kir
imp "greetings" as messages
```

The alias can be used to access declarations through the imported module:

```kir
imp "greetings" as messages

fun main() {
    messages.greet()
}
```

An alias gives the imported module a different name within the importing module.

If an alias is not specified, Kir uses the imported file's name as the default module alias.

Aliases must be unique within the importing module. Declaring the same alias more than once causes a compilation error.

## Packages

A file can declare a package using the `pkg` keyword.

```kir
pkg app.tools

pub fun version(): string {
    return "1.0"
}
```

Package names can contain multiple identifier components separated by dots.

For example:

```kir
pkg "app.network.http"
```

The package declaration identifies the package associated with the module. Package information is also used when checking declaration visibility.

## Public and Private Declarations

Declarations are private by default.

Use `pub` to make a supported declaration accessible from other modules.

For example:

```kir
pub fun add(a: int, b: int): int {
    return a + b
}

fun internalHelper(): int {
    return 42
}
```

Here:
- `add` is public and can be accessed from other modules.
- `internalHelper` is private and cannot be accessed from other modules.

The `pub` modifier is supported for functions, classes, enums, global variables, and supported class or enum members.

Keep implementation details private when they do not need to be accessed externally.

## Complete Example

This example shows a small project with a module that provides a reusable function.

Project structure:

```text
project/
├── main.kir
└── math.kir
```

`math.kir`:

```kir
pub fun add(a: int, b: int): int {
    return a + b
}
```

`main.kir`:

```kir
imp "kir/io/println"
imp "math"

fun main() {
    let result = add(10, 20)
    println(result)
}
```

Output:

```text
30
```

The `main.kir` file imports `math.kir` and calls its public `add` function.

## That's It!

Modules help you split a program into separate files and reuse declarations.

- Use `imp "path"` to import a module.
- Use `as` to assign an alias to an import.
- Use `pkg` to declare a package name.
- Use `pub` to expose supported declarations.
- Declarations are private by default.
- Use `/` to separate directories in module paths.
- The `.kir` and `.bkir` extensions can be omitted from import paths.