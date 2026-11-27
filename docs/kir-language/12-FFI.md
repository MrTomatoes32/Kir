# FFI

The Foreign Function Interface (FFI) allows Kir programs to interact with code implemented outside the language.

Kir supports two kinds of external function declarations:

- Runtime API declarations, which call functions provided by the Kir runtime.
- Native library declarations, which call functions exported by external libraries through KFFI.

Both use the `extern` keyword, but their behavior is different.

## Runtime API Functions

Use `extern fun` to declare a function provided by the Kir runtime.

```kir
extern fun runtimeFunction(value: int): int
```

This declares an external function without specifying a native library.

When the function is called, the VM forwards the call to its Runtime API using the declared function name.

The runtime must provide an implementation with a matching name and compatible arguments.

An `extern fun` declaration does not automatically load an arbitrary native library.

## Native Library Functions

Use `extern` followed by a library path to declare functions provided by a native library.

```kir
extern "native-library" {
    pub fun process(value: int): int
}
```

The library path identifies the native library that contains the function.

The function name is used to resolve the exported native symbol.

For example, the declaration above describes a function named `process` exported by `native-library`.

The library name is only an example. Replace it with an actual library available in the target environment.

## Calling Native Functions

After declaring a native function, call it like a regular Kir function.

```kir
extern "native-library" {
    pub fun process(value: int): int
}

fun main() {
    let result = process(42)
}
```

When `process` is called, the VM uses KFFI to:

1. Load the specified native library.
2. Resolve the requested function symbol.
3. Prepare the native function call.
4. Pass the arguments to the function.
5. Retrieve the return value, if one is declared.

The actual behavior depends on the native library and its exported functions.

## Function Signatures

An external declaration must match the native function's signature and ABI.

Pay attention to:

- Function name.
- Parameter count.
- Parameter order.
- Parameter types.
- Return type.
- Native calling convention and ABI requirements.

For example:

```kir
extern "native-library" {
    pub fun calculate(value: int, multiplier: int): int
}
```

The declaration describes a function that accepts two integer arguments and returns an integer.

The native implementation must use a compatible signature.

Incorrect declarations can cause runtime errors or undefined behavior.

## Variadic Functions

Kir supports variadic external function declarations.

A variadic declaration places `...` after the final fixed parameter.

```kir
extern "native-library" {
    pub fun logMessage(format: string, ...): int
}
```

The parameters before `...` are fixed parameters. Additional arguments can be passed when calling the function.

Variadic calls use the native ABI's variadic calling convention.

The VM prepares variadic calls through the KFFI implementation.

When using variadic functions, make sure that additional arguments have the types and representations expected by the native function.

## Public External Declarations

External declarations can use `pub` to make them accessible from other modules.

```kir
extern "native-library" {
    pub fun process(value: int): int
}
```

Without `pub`, the declaration is private by default.

Use public declarations when other modules need to call the external function.

## Platform Compatibility

Native libraries are platform-dependent.

KFFI provides platform-specific implementations for supported operating systems.

For example:

- Linux uses dynamic library loading and symbol resolution through its native library facilities.
- Windows uses Windows library loading and exported symbol resolution.

Library names and paths are not necessarily portable between operating systems.

A library available on Linux might have a different name or might not exist on Windows.

Before using a native library, verify that it is available for the target operating system and architecture.

## Safety and Reliability

FFI calls cross the boundary between Kir and native code.

Kir's type checker cannot guarantee that an external implementation follows the signature declared in your source code.

To make FFI calls more reliable:

- Verify the native function's actual signature.
- Use compatible parameter and return types.
- Check the native library's documentation.
- Follow the library's memory ownership requirements.
- Make sure pointers and memory passed to native code remain valid for the required lifetime.
- Test native calls on every platform you intend to support.

An incorrect native function declaration can lead to crashes, corrupted data, or other unexpected behavior.

## That's It!

FFI allows Kir programs to interact with external implementations.

- Use `extern fun` for functions provided by the Kir Runtime API.
- Use `extern "library-path" { ... }` for functions exported by native libraries.
- Use `pub` to expose supported external declarations.
- Use `...` to declare variadic external functions.
- KFFI handles native library loading, symbol resolution, and function invocation.
- Make sure native declarations match the actual function signatures and ABI.