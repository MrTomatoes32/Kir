# Building Kir

This guide explains how to build the Kir compiler (`kirc`), virtual machine (`kvm`) and bytecode inspector (`kird`) from source.

## Requirements

- CMake 3.20+
- C++20 compatible compiler
- Git
- libffi
- libarchive
- libcurl
- Threads

### Linux

Install dependencies (Ubuntu/Debian):

```bash
sudo apt update
sudo apt install -y \
    cmake g++ make pkg-config \
    libffi-dev libarchive-dev libcurl4-openssl-dev
```

### Windows

- Visual Studio 2022 with C++ build tools
- CMake
- vcpkg

Install dependencies:

```powershell
vcpkg install libffi:x64-windows libarchive:x64-windows curl:x64-windows
```

## Build

Clone the repository:

```bash
git clone https://github.com/MrTomatoes32/Kir.git
cd Kir
```

Configure the project:

```bash
cmake -S . -B build
```

Build all targets:

```bash
cmake --build build --parallel 2
```

### Release Build

For an optimized build:

**Linux:**

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
```

**Windows:**

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 2
```

## Build Targets

| Target | Description |
|---|---|
| `kirc` | Kir compiler |
| `kvm` | Kir virtual machine |
| `kird` | Kir bytecode inspector |

Build individual targets:

```bash
cmake --build build --target kirc
cmake --build build --target kvm
cmake --build build --target kird
```

## Output

After a successful build:

- Linux: executables are generated inside `build/`.
- Windows: executables are generated inside their respective `build/<target>/Release/` directories.

All three tools are built from the same CMake project.