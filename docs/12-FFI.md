# FFI

The Foreign Function Interface (FFI) allows Kir programs to call functions implemented in native libraries. This is useful when you need to use operating-system APIs or existing C libraries.

In Kir, native functions are declared with `extern`. These declarations describe functions implemented outside Kir; they do not contain a Kir function body.

## Declaring an External Function

Use `extern fun` to declare a function provided by native code. Write its parameter types and return type so they match the native function's signature.

```kir
extern fun puts(text: string): int
```

This declares `puts`, a function commonly provided by the C standard library. The declaration tells Kir the function's name, parameter type, and return type.

An external function is only a declaration. Its implementation must be available in a native library that the runtime can load.

## Declaring a Native Library

You can group external function declarations inside an `extern` library block. Write the library path as a string, followed by a block containing the function declarations.

```kir
extern "libc.so" {
    pub fun puts(text: string): int
}
```

The example uses the Linux C standard library name `libc.so`. Library names and paths depend on the operating system and environment, so this exact path is not portable to every platform.

Use `pub` when the external declaration needs to be accessible from other modules.

## Calling an External Function

After declaring an external function, call it like a regular function.

```kir
extern "libc.so" {
    pub fun puts(text: string): int
}

fun main() {
    puts("Hello from native code!")
}
```

On a compatible Linux environment where the declared library and function are available, the output is:

```text
Hello from native code!
```

The function call is written in Kir, but the implementation is provided by the native library and invoked through the runtime's FFI support.

## Function Signatures

An external declaration must match the native function's signature. Pay attention to the function name, parameter order, parameter types, and return type.

For example, a declaration for a native function that accepts an integer and returns an integer could look like this:

```kir
extern "native-library" {
    pub fun process(value: int): int
}
```

Here, `native-library` is a placeholder, not the name of a real library. Replace it with the library that actually provides `process`, and use types compatible with that function's native ABI.

An incorrect signature can cause compilation errors, runtime errors, or unsafe behavior. Do not assume that two types are interchangeable just because their values look similar.

## Variadic Functions

Some native functions accept a variable number of arguments. Kir supports variadic external function declarations by placing `...` after the final fixed parameter.

```kir
extern "native-library" {
    pub fun logMessage(format: string, ...): int
}
```

This is a syntax example only: `native-library` and `logMessage` are placeholders. Variadic calls have additional native ABI requirements, and the arguments must match the native function's expectations. Use this feature only when you know the native function's calling convention and argument rules.

## Platform Compatibility

FFI depends on native libraries installed for the target operating system and architecture.

- The library must exist in the target environment.
- The requested native function must be exported by that library.
- The declaration must match the native function's ABI.
- Library names and paths may differ between Linux, Windows, macOS, and other platforms.

A program that uses a platform-specific native library may need different declarations or library paths on other systems.

## Safety and Reliability

FFI crosses the boundary between Kir and native code. Kir's type checking cannot guarantee that an external library follows the declaration you wrote.

To make FFI calls more reliable:

- Verify the native function's official signature.
- Use compatible parameter and return types.
- Check the native library's documentation for ownership and memory requirements.
- Avoid passing invalid pointers or values that the native function does not expect.
- Test FFI code on each platform you intend to support.

## That's It!

FFI lets Kir call functions implemented in native libraries.

- Use `extern fun` to declare an external function.
- Use `extern "library-path" { ... }` to group declarations for a native library.
- Use `pub` when a declaration needs to be public.
- Match the native function's signature and ABI.
- Remember that native library names and availability depend on the target platform.