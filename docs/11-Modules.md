# Modules

Modules let you organize a Kir program across multiple source files. They help you separate related functions, classes, and other declarations into reusable parts.

In Kir, you can import another module with the `imp` keyword. Module paths are written as strings, and imports can use an optional alias.

## Creating a Module

A module is a Kir source file. For example, create a file named `greetings.kir`:

```kir
pub fun greet() {
    println("Hello from greetings!")
}
```

The `pub` keyword makes `greet` public so it can be accessed from another module. Declarations are private by default.

## Importing a Module

Use `imp` followed by a quoted module path to import another file. The path is relative to the project's source root, and the file extension can be omitted.

For example, with these files:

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

The imported file is loaded as a module, so its public declarations can be made available to the importing program.

## Module Paths

Module paths use forward slashes (`/`) to separate directories. The compiler looks for a compiled `.bkir` module first and then a `.kir` source file.

For example, with this project structure:

```text
project/
├── main.kir
└── utils/
    └── messages.kir
```

You can import `messages.kir` using its path without the extension:

```kir
imp "utils/messages"
```

Avoid empty path components, absolute paths, and `.` or `..` path components in imports.

## Import Aliases

You can assign an alias to an imported module using `as`. An alias gives the import a different name within the importing program.

```kir
imp "greetings" as messages
```

The alias is declared after the module path. Use aliases when you want an import to have a shorter or clearer name.

## Packages

A file can declare a package using `pkg`. Package names can contain multiple identifier parts separated by dots.

```kir
pkg app.tools

pub fun version(): string {
    return "1.0"
}
```

The package declaration identifies the package associated with the file. Package names must use valid identifier components separated by dots.

## Public and Private Declarations

Declarations are private by default. Add `pub` to expose a supported declaration to other modules.

```kir
pub fun add(a: int, b: int): int {
    return a + b
}

fun internalHelper(): int {
    return 42
}
```

Here, `add` is public, while `internalHelper` remains private.

Use public declarations for the parts of a module that other files need. Keep implementation details private when they do not need to be accessed externally.

## Complete Example

This example shows a small project with a module that provides a reusable function.

`math.kir`:

```kir
pub fun add(a: int, b: int): int {
    return a + b
}
```

`main.kir`:

```kir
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

Modules help you split a program into separate files and reuse public declarations.

- Use `imp "path"` to import a module.
- Use `as` to give an import an alias.
- Use `pkg` to declare a package name.
- Use `pub` to expose supported declarations.
- Remember that declarations are private by default.
- Module paths use `/` to separate directories and omit the `.kir` extension.
