# Building Kir

This guide explains how to build the Kir compiler (`kirc`), virtual machine (`kvm`) and bytecode inspector (`kird`) from source.

## Requirements

Kir requires the following tools and libraries:

- CMake 3.20 or newer
- C++20 compatible compiler
- Git
- Make or Ninja
- pkg-config
- libffi
- libarchive
- libcurl
- Threads

## Installing Dependencies

### Linux

#### Ubuntu / Debian

```bash
sudo apt update

sudo apt install -y \
    git \
    cmake \
    g++ \
    make \
    pkg-config \
    libffi-dev \
    libarchive-dev \
    libcurl4-openssl-dev
```

#### Fedora

```bash
sudo dnf install -y \
    git \
    cmake \
    gcc-c++ \
    make \
    pkgconf-pkg-config \
    libffi-devel \
    libarchive-devel \
    libcurl-devel
```

#### Arch Linux

```bash
sudo pacman -S --needed \
    git \
    cmake \
    gcc \
    make \
    pkgconf \
    libffi \
    libarchive \
    curl
```

### Windows

Install the following tools:

- Visual Studio 2022 with Desktop development with C++ workload
- CMake
- Git
- vcpkg

Install the required dependencies:

```powershell
vcpkg install libffi:x64-windows libarchive:x64-windows curl:x64-windows
```

Set the `VCPKG_ROOT` environment variable to your vcpkg installation directory.

## Getting the Source Code

Clone the Kir repository:

```bash
git clone https://github.com/MrTomatoes32/Kir.git
cd Kir
```

To update an existing repository:

```bash
git pull
```

## Configuring the Build

Kir uses CMake to configure the project and resolve its dependencies.

### Linux

Configure the project using the Release configuration:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

### Windows

Configure the project using Visual Studio 2022:

```powershell
cmake -S . -B build `
    -G "Visual Studio 17 2022" `
    -A x64 `
    -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
```

## Building Kir

Always use the Release configuration for production builds.

### Linux

```bash
cmake --build build --parallel 2
```

### Windows

```powershell
cmake --build build --config Release --parallel 2
```

The Release configuration enables compiler optimizations and is recommended for normal usage.

## Building Individual Targets

Kir provides three executable targets:

| Target | Description |
|---|---|
| `kirc` | Kir compiler. Compiles `.kir` source files into `.bkir` bytecode. |
| `kvm` | Kir virtual machine. Executes compiled Kir bytecode. |
| `kird` | Kir bytecode inspector. Displays information about compiled bytecode. |

Build individual targets:

### Linux

```bash
cmake --build build --target kirc --parallel 2
cmake --build build --target kvm --parallel 2
cmake --build build --target kird --parallel 2
```

### Windows

```powershell
cmake --build build --config Release --target kirc --parallel 2
cmake --build build --config Release --target kvm --parallel 2
cmake --build build --config Release --target kird --parallel 2
```

## Build Output

After a successful build, the executables are generated in the following locations.

### Linux

```text
build/
├── kirc
├── kvm
└── kird
```

### Windows

```text
build/
├── kirc/
│   └── Release/
│       └── kirc.exe
├── kvm/
│   └── Release/
│       └── kvm.exe
└── kird/
    └── Release/
        └── kird.exe
```

The exact output location depends on the CMake target configuration.

## Cleaning the Build

Remove previously generated build files.

### Linux

```bash
rm -rf build
```

### Windows

```powershell
Remove-Item -Recurse -Force build
```

After cleaning, configure the project again before building.

## Rebuilding the Project

To rebuild Kir after modifying its source code:

### Linux

```bash
cmake --build build --clean-first --parallel 2
```

### Windows

```powershell
cmake --build build --config Release --clean-first --parallel 2
```

## Build Verification

After building, verify that all three executables work correctly.

### Linux

```bash
./build/kirc --help
./build/kvm --help
./build/kird --help
```

### Windows

```powershell
.\build\kirc\Release\kirc.exe --help
.\build\kvm\Release\kvm.exe --help
.\build\kird\Release\kird.exe --help
```

## Troubleshooting

### CMake Cannot Find a Dependency

Make sure all required development libraries are installed.

On Linux, check whether `pkg-config` can locate the libraries:

```bash
pkg-config --modversion libffi
pkg-config --modversion libcurl
pkg-config --modversion libarchive
```

### CMake Configuration Fails

Remove the existing build directory and configure the project again:

```bash
rm -rf build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

### Windows Dependency Errors

Verify that:

- vcpkg is installed correctly.
- `VCPKG_ROOT` points to the correct directory.
- Dependencies were installed for the x64 architecture.
- CMake uses the vcpkg toolchain file.

### C++20 Compatibility Errors

Make sure your compiler supports C++20 and that CMake detects the correct compiler version.

## Additional Notes

- Kir uses C++20.
- CMake is the project's build system.
- Release builds are recommended for normal usage.
- Debug builds are intended for development and debugging.
- `kirc`, `kvm` and `kird` are built from the same CMake project.
