## Kir

<p align="center">
  <img src="images/logo.png" width="128" alt="Kir logo">
</p>

## Introduction

Kir is a cross-platform programming language designed to be simple and comfortable to use.

Its syntax is inspired by Kotlin, while incorporating selected features from C and Rust.

Kir has its own compiler, `kirc`, which compiles source code into bytecode, and a virtual machine, `kvm`, which executes it.

Kir was created as a personal project to build a programming language that is lightweight, easy to use, and designed around its own syntax and features.

Kir is actively developed, and its features may evolve over time.

> [!WARNING]
> **Kir is still experimental and under active development.**
>
> Things are still changing, so some features, syntax, and language conventions may be updated or changed in future versions. Code written for one version might not work the same way in another.
>
> If you're trying Kir out, keep in mind that it's not a finished language yet. Thanks for checking out the project while it's being built!

## Why?

I created Kir because I wanted a programming language that felt right for me to use.

I like Kotlin's readable syntax, but I wanted something lighter while still having some of the features I find useful in C and Rust.

I also wanted to build my own compiler and virtual machine instead of relying on someone else's implementation.

My goal is to make Kir simple to write, comfortable to use, and capable of running across different platforms.

## Features

- Kotlin-inspired syntax with selected features from C and Rust
- Static type checking at compile time
- Type inference and explicit type declarations
- Signed and unsigned integer types: `byte`, `ubyte`, `short`, `ushort`, `int`, `uint`, `long`, `ulong`
- Platform-sized integer types: `size` and `usize`
- Built-in `float`, `string`, `char`, and `bool` types
- Nullable types and `null` values
- Variables declared with `let`
- Functions with typed parameters and return types
- Function and method overloading
- Generic functions, classes, and methods
- Classes with fields, constructors, and methods
- Single inheritance
- Enums with constants, associated arguments, fields, and methods
- Arrays with literals, allocation, indexing, and length operations
- Conditional statements: `if`, `else if`, and `else`
- `while` loops and range-based `for` loops
- Loop control with `break` and `continue`
- Return statements with `return`
- Arithmetic, comparison, logical, and unary operators
- Bitwise operators: `&`, `|`, `^`, `~`, `<<`, and `>>`
- Compound assignment operators, including arithmetic and bitwise assignments
- Range expressions using `..`
- Runtime type checks using `is`
- String concatenation using `+`
- Packages and module imports with optional aliases
- Visibility modifiers using `pub`, with private visibility by default
- Foreign Function Interface (FFI) for calling native library functions, including variadic functions
- Automatic garbage collection for objects and arrays
- Custom bytecode format: `.bkir`
- Dedicated compiler, `kirc`, and virtual machine, `kvm`
- Modular compilation and bytecode execution
- Built-in `print()` and `println()` functions
- Cross-platform language design

## Getting Started

Kir is a statically typed programming language currently under active development.

### Installation

There are two ways to install Kir.

#### 1. Build from Source

#### Build Requirements

To build KIR from source, you need the following tools and libraries:

| Dependency | Requirement | Purpose |
|---|---|---|
| CMake | 3.20 or newer | Configures the build |
| C++ compiler | C++20 support | Compiles Kir projects |
| Visual Studio 2022 Build Tools | Required on Windows when using MSVC | Provides the MSVC C++ compiler and build tools |
| Clang / LLVM | Recommended | Alternative C++ compiler toolchain |
| pkg-config | Required on non-Windows platforms | Detects libffi |
| libffi | Required on all platforms | Provides the Foreign Function Interface (FFI) for native function calls |
| CMake generator | Make, Ninja, or Visual Studio | Generates build files and runs the build process |

Clone the repository:

```bash
git clone https://github.com/MrTomatoes32/Kir.git
cd Kir
```

Build the compiler (`kirc`) and virtual machine (`kvm`) using CMake:

```bash
cmake -S . -B build
cmake --build build
```

#### 2. GitHub Releases

Download a prebuilt version of Kir from [GitHub Releases](https://github.com/MrTomatoes32/Kir/releases).

Choose the archive for your platform and extract it.

### Environment Setup

Set the `KIR_HOME` environment variable to your Kir installation directory.

**Linux / macOS (Bash)**

```bash
export KIR_HOME="/path/to/Kir"
export PATH="$KIR_HOME/bin:$PATH"
```

**Windows (PowerShell)**

```powershell
$env:KIR_HOME = "C:\path\to\Kir"
$env:Path = "$env:KIR_HOME\bin;$env:Path"
```

**Windows (Batch File)**

```batch
set KIR_HOME=C:\path\to\Kir
set PATH=%KIR_HOME%\bin;%PATH%
```

Replace `/path/to/Kir` with the actual path to your Kir installation.

## KVM Platform Support

**Legend:**
- ✅ — Build and execution verified
- 🟡 — Partially tested; further verification required
- ❌ — Known to be unsupported
- ⚪ — Not yet tested

| Operating System | x86_64 | arm64 | i686 | arm |
|---|---|---|---|---|
| linux | 🟡 | 🟡 | ⚪ | ⚪ |
| windows | 🟡 | ⚪ | ⚪ | ⚪ |
| macOS | ⚪ | ⚪ | ⚪ | ⚪ |
| freeBSD | ⚪️ | ⚪️ | ⚪️ | ⚪️ |
| netBSD | ⚪ | ⚪ | ⚪ | ⚪ |

### Hello, World!

Create a file named `main.kir`:

```kir
imp "kir/io/println"

fun main() {
    println("Hello, World!")
}
```

### Compile and Run

Compile the source file into Kir bytecode (`.bkir`):

```bash
kirc -c main.kir
```

Run the compiled program using the Kir Virtual Machine:

```bash
kvm main.bkir
```

### Documentation

See the [documentation](docs/) to learn more about Kir's syntax, types, operators, and other language features.

**Note:** Kir is under active development. Features, syntax, and commands may change between releases.