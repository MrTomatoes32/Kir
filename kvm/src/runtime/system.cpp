#include "runtime.hpp"
#include "vm.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#else
#include <fcntl.h>
#include <pwd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace fs = std::filesystem;

std::string lastSystemError;
std::string lastProcessStdout;
std::string lastProcessStderr;
std::int32_t lastProcessExitCode = -1;

struct ManagedProcess {
#ifdef _WIN32
    HANDLE process = nullptr;
    HANDLE thread = nullptr;
#else
    pid_t pid = -1;
#endif
    bool finished = false;
    std::int32_t exitCode = -1;
};

std::unordered_map<std::int32_t, ManagedProcess> managedProcesses;

void clearSystemError() {
    lastSystemError.clear();
}

void setSystemError(const std::string& functionName, const std::string& message) {
    lastSystemError = functionName + ": " + message;
}

void checkArgumentCount(
    const std::vector<RegisterValue>& arguments,
    std::size_t expected,
    const char* functionName
) {
    if (arguments.size() != expected) {
        throw std::runtime_error(
            std::string(functionName) + " expects " +
            std::to_string(expected) + " argument(s)"
        );
    }
}

const std::string& getStringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value = std::get_if<std::string>(&arguments.at(index));
    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) + " expects a string argument"
        );
    }
    return *value;
}

std::int32_t getIntArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value = std::get_if<std::int32_t>(&arguments.at(index));
    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) + " expects an int argument"
        );
    }
    return *value;
}

std::vector<std::string> getStringArrayArgument(
    VM& vm,
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* reference = std::get_if<ArrayReference>(&arguments.at(index));
    if (reference == nullptr) {
        throw std::runtime_error(
            std::string(functionName) + " expects a string[] argument"
        );
    }

    const auto& elements = vm.getArrayElements(*reference);
    std::vector<std::string> result;
    result.reserve(elements.size());

    for (const RegisterValue& element : elements) {
        const auto* value = std::get_if<std::string>(&element);
        if (value == nullptr) {
            throw std::runtime_error(
                std::string(functionName) + " expects every array element to be a string"
            );
        }
        result.push_back(*value);
    }

    return result;
}

template <typename T, typename Action>
T safeSystemOperation(
    const char* functionName,
    const T& fallback,
    Action&& action
) {
    clearSystemError();
    try {
        return action();
    } catch (const std::exception& error) {
        setSystemError(functionName, error.what());
        return fallback;
    }
}

std::string getOSName() {
#ifdef _WIN32
    return "Windows";
#elif defined(__ANDROID__)
    return "Android";
#elif defined(__linux__)
    return "Linux";
#else
    return "Unknown";
#endif
}

std::string getOSVersion() {
#ifdef _WIN32
    OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
#pragma warning(push)
#pragma warning(disable: 4996)
    const BOOL ok = GetVersionExW(&info);
#pragma warning(pop)
    if (!ok) {
        throw std::system_error(
            static_cast<int>(GetLastError()),
            std::system_category(),
            "GetVersionExW failed"
        );
    }
    return std::to_string(info.dwMajorVersion) + "." +
           std::to_string(info.dwMinorVersion) + "." +
           std::to_string(info.dwBuildNumber);
#else
    struct utsname info {};
    if (uname(&info) != 0) {
        throw std::system_error(errno, std::generic_category(), "uname failed");
    }
    return info.release;
#endif
}

std::string getArchitecture() {
#if defined(_M_X64) || defined(__x86_64__)
    return "x86_64";
#elif defined(_M_IX86) || defined(__i386__)
    return "x86";
#elif defined(_M_ARM64) || defined(__aarch64__)
    return "aarch64";
#elif defined(_M_ARM) || defined(__arm__)
    return "arm";
#elif defined(__riscv) && __riscv_xlen == 64
    return "riscv64";
#else
    return "unknown";
#endif
}

#ifdef _WIN32
std::wstring utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
        static_cast<int>(value.size()), nullptr, 0
    );
    if (length <= 0) {
        throw std::system_error(
            static_cast<int>(GetLastError()),
            std::system_category(),
            "UTF-8 to UTF-16 conversion failed"
        );
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    if (MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
            static_cast<int>(value.size()), result.data(), length
        ) <= 0) {
        throw std::system_error(
            static_cast<int>(GetLastError()),
            std::system_category(),
            "UTF-8 to UTF-16 conversion failed"
        );
    }
    return result;
}

std::string wideToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
        nullptr, 0, nullptr, nullptr
    );
    if (length <= 0) {
        throw std::system_error(
            static_cast<int>(GetLastError()),
            std::system_category(),
            "UTF-16 to UTF-8 conversion failed"
        );
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    if (WideCharToMultiByte(
            CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
            result.data(), length, nullptr, nullptr
        ) <= 0) {
        throw std::system_error(
            static_cast<int>(GetLastError()),
            std::system_category(),
            "UTF-16 to UTF-8 conversion failed"
        );
    }
    return result;
}

std::wstring quoteWindowsArgument(const std::wstring& value) {
    if (!value.empty() && value.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        return value;
    }

    std::wstring result = L"\"";
    std::size_t backslashes = 0;
    for (wchar_t character : value) {
        if (character == L'\\') {
            ++backslashes;
            continue;
        }
        if (character == L'\"') {
            result.append(backslashes * 2 + 1, L'\\');
            result.push_back(L'\"');
            backslashes = 0;
            continue;
        }
        result.append(backslashes, L'\\');
        backslashes = 0;
        result.push_back(character);
    }
    result.append(backslashes * 2, L'\\');
    result.push_back(L'\"');
    return result;
}

std::wstring makeWindowsCommandLine(
    const std::string& program,
    const std::vector<std::string>& arguments
) {
    std::wstring commandLine = quoteWindowsArgument(utf8ToWide(program));
    for (const std::string& argument : arguments) {
        commandLine.push_back(L' ');
        commandLine += quoteWindowsArgument(utf8ToWide(argument));
    }
    return commandLine;
}

void readWindowsPipe(HANDLE pipe, std::string& output) {
    char buffer[4096];
    DWORD bytesRead = 0;
    while (ReadFile(pipe, buffer, sizeof(buffer), &bytesRead, nullptr) && bytesRead > 0) {
        output.append(buffer, static_cast<std::size_t>(bytesRead));
    }
    CloseHandle(pipe);
}

std::int32_t checkedProcessId(DWORD processId) {
    if (processId == 0 || processId > static_cast<DWORD>(std::numeric_limits<std::int32_t>::max())) {
        throw std::runtime_error("process id does not fit in Kir int");
    }
    return static_cast<std::int32_t>(processId);
}

#else

std::int32_t checkedProcessId(pid_t processId) {
    if (processId <= 0 ||
        static_cast<std::uint64_t>(processId) >
            static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max())) {
        throw std::runtime_error("process id does not fit in Kir int");
    }
    return static_cast<std::int32_t>(processId);
}

void readPosixPipe(int descriptor, std::string& output) {
    char buffer[4096];
    for (;;) {
        const ssize_t count = ::read(descriptor, buffer, sizeof(buffer));
        if (count > 0) {
            output.append(buffer, static_cast<std::size_t>(count));
            continue;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        break;
    }
    ::close(descriptor);
}

std::vector<char*> makePosixArgv(
    const std::string& program,
    const std::vector<std::string>& arguments
) {
    std::vector<char*> argv;
    argv.reserve(arguments.size() + 2);
    argv.push_back(const_cast<char*>(program.c_str()));
    for (const std::string& argument : arguments) {
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);
    return argv;
}

void setCloseOnExec(int descriptor) {
    const int flags = fcntl(descriptor, F_GETFD);
    if (flags < 0 || fcntl(descriptor, F_SETFD, flags | FD_CLOEXEC) < 0) {
        throw std::system_error(errno, std::generic_category(), "fcntl failed");
    }
}

void readExecErrorPipe(int descriptor) {
    int childError = 0;
    std::size_t total = 0;
    char* destination = reinterpret_cast<char*>(&childError);
    while (total < sizeof(childError)) {
        const ssize_t count = ::read(
            descriptor, destination + total, sizeof(childError) - total
        );
        if (count == 0) {
            break;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            const int error = errno;
            ::close(descriptor);
            throw std::system_error(error, std::generic_category(), "reading exec status failed");
        }
        total += static_cast<std::size_t>(count);
    }
    ::close(descriptor);
    if (total == sizeof(childError)) {
        throw std::system_error(childError, std::generic_category(), "cannot execute process");
    }
}

void childWriteExecError(int descriptor, int error) {
    const char* bytes = reinterpret_cast<const char*>(&error);
    std::size_t written = 0;
    while (written < sizeof(error)) {
        const ssize_t count = ::write(descriptor, bytes + written, sizeof(error) - written);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            break;
        }
        written += static_cast<std::size_t>(count);
    }
}

pid_t startPosixProcess(
    const std::string& program,
    const std::vector<std::string>& arguments
) {
    if (program.empty()) {
        throw std::runtime_error("program cannot be empty");
    }

    std::vector<char*> argv = makePosixArgv(program, arguments);
    int errorPipe[2];
    if (pipe(errorPipe) != 0) {
        throw std::system_error(errno, std::generic_category(), "pipe failed");
    }
    try {
        setCloseOnExec(errorPipe[1]);
    } catch (...) {
        ::close(errorPipe[0]);
        ::close(errorPipe[1]);
        throw;
    }

    const pid_t child = fork();
    if (child < 0) {
        const int error = errno;
        ::close(errorPipe[0]);
        ::close(errorPipe[1]);
        throw std::system_error(error, std::generic_category(), "fork failed");
    }

    if (child == 0) {
        ::close(errorPipe[0]);
        execvp(program.c_str(), argv.data());
        const int error = errno;
        childWriteExecError(errorPipe[1], error);
        _exit(127);
    }

    ::close(errorPipe[1]);
    try {
        readExecErrorPipe(errorPipe[0]);
    } catch (...) {
        int status = 0;
        while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
        }
        throw;
    }
    return child;
}

std::int32_t decodeWaitStatus(int status) {
    if (WIFEXITED(status)) {
        return static_cast<std::int32_t>(WEXITSTATUS(status));
    }
    if (WIFSIGNALED(status)) {
        return static_cast<std::int32_t>(128 + WTERMSIG(status));
    }
    return -1;
}

#endif

std::int32_t runProcessWithCapture(
    const std::string& program,
    const std::vector<std::string>& arguments,
    std::string& standardOutput,
    std::string& standardError
) {
    if (program.empty()) {
        throw std::runtime_error("program cannot be empty");
    }

#ifdef _WIN32
    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE stdoutRead = nullptr;
    HANDLE stdoutWrite = nullptr;
    HANDLE stderrRead = nullptr;
    HANDLE stderrWrite = nullptr;
    HANDLE stdinHandle = nullptr;

    if (!CreatePipe(&stdoutRead, &stdoutWrite, &security, 0)) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "CreatePipe stdout failed");
    }
    if (!SetHandleInformation(stdoutRead, HANDLE_FLAG_INHERIT, 0)) {
        const DWORD error = GetLastError();
        CloseHandle(stdoutRead); CloseHandle(stdoutWrite);
        throw std::system_error(static_cast<int>(error), std::system_category(), "SetHandleInformation stdout failed");
    }
    if (!CreatePipe(&stderrRead, &stderrWrite, &security, 0)) {
        const DWORD error = GetLastError();
        CloseHandle(stdoutRead); CloseHandle(stdoutWrite);
        throw std::system_error(static_cast<int>(error), std::system_category(), "CreatePipe stderr failed");
    }
    if (!SetHandleInformation(stderrRead, HANDLE_FLAG_INHERIT, 0)) {
        const DWORD error = GetLastError();
        CloseHandle(stdoutRead); CloseHandle(stdoutWrite);
        CloseHandle(stderrRead); CloseHandle(stderrWrite);
        throw std::system_error(static_cast<int>(error), std::system_category(), "SetHandleInformation stderr failed");
    }

    stdinHandle = CreateFileW(
        L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &security, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr
    );
    if (stdinHandle == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        CloseHandle(stdoutRead); CloseHandle(stdoutWrite);
        CloseHandle(stderrRead); CloseHandle(stderrWrite);
        throw std::system_error(static_cast<int>(error), std::system_category(), "opening NUL stdin failed");
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = stdinHandle;
    startup.hStdOutput = stdoutWrite;
    startup.hStdError = stderrWrite;

    PROCESS_INFORMATION process{};
    std::wstring commandLine = makeWindowsCommandLine(program, arguments);
    const BOOL created = CreateProcessW(
        nullptr, commandLine.data(), nullptr, nullptr, TRUE,
        0, nullptr, nullptr, &startup, &process
    );

    CloseHandle(stdinHandle);
    CloseHandle(stdoutWrite);
    CloseHandle(stderrWrite);

    if (!created) {
        const DWORD error = GetLastError();
        CloseHandle(stdoutRead);
        CloseHandle(stderrRead);
        throw std::system_error(static_cast<int>(error), std::system_category(), "CreateProcessW failed");
    }

    std::thread stdoutReader(readWindowsPipe, stdoutRead, std::ref(standardOutput));
    std::thread stderrReader(readWindowsPipe, stderrRead, std::ref(standardError));

    const DWORD waitResult = WaitForSingleObject(process.hProcess, INFINITE);
    if (waitResult != WAIT_OBJECT_0) {
        const DWORD error = GetLastError();
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, INFINITE);
        stdoutReader.join();
        stderrReader.join();
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        throw std::system_error(static_cast<int>(error), std::system_category(), "waiting for process failed");
    }

    DWORD exitCode = 0;
    if (!GetExitCodeProcess(process.hProcess, &exitCode)) {
        const DWORD error = GetLastError();
        stdoutReader.join();
        stderrReader.join();
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        throw std::system_error(static_cast<int>(error), std::system_category(), "GetExitCodeProcess failed");
    }

    stdoutReader.join();
    stderrReader.join();
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<std::int32_t>(exitCode);
#else
    std::vector<char*> argv = makePosixArgv(program, arguments);
    int stdoutPipe[2];
    int stderrPipe[2];
    int errorPipe[2];

    if (pipe(stdoutPipe) != 0) {
        throw std::system_error(errno, std::generic_category(), "pipe stdout failed");
    }
    if (pipe(stderrPipe) != 0) {
        const int error = errno;
        ::close(stdoutPipe[0]); ::close(stdoutPipe[1]);
        throw std::system_error(error, std::generic_category(), "pipe stderr failed");
    }
    if (pipe(errorPipe) != 0) {
        const int error = errno;
        ::close(stdoutPipe[0]); ::close(stdoutPipe[1]);
        ::close(stderrPipe[0]); ::close(stderrPipe[1]);
        throw std::system_error(error, std::generic_category(), "pipe exec status failed");
    }
    try {
        setCloseOnExec(errorPipe[1]);
    } catch (...) {
        ::close(stdoutPipe[0]); ::close(stdoutPipe[1]);
        ::close(stderrPipe[0]); ::close(stderrPipe[1]);
        ::close(errorPipe[0]); ::close(errorPipe[1]);
        throw;
    }

    const pid_t child = fork();
    if (child < 0) {
        const int error = errno;
        ::close(stdoutPipe[0]); ::close(stdoutPipe[1]);
        ::close(stderrPipe[0]); ::close(stderrPipe[1]);
        ::close(errorPipe[0]); ::close(errorPipe[1]);
        throw std::system_error(error, std::generic_category(), "fork failed");
    }

    if (child == 0) {
        ::close(errorPipe[0]);
        ::close(stdoutPipe[0]);
        ::close(stderrPipe[0]);
        if (dup2(stdoutPipe[1], STDOUT_FILENO) < 0 ||
            dup2(stderrPipe[1], STDERR_FILENO) < 0) {
            const int error = errno;
            childWriteExecError(errorPipe[1], error);
            _exit(127);
        }
        ::close(stdoutPipe[1]);
        ::close(stderrPipe[1]);
        execvp(program.c_str(), argv.data());
        const int error = errno;
        childWriteExecError(errorPipe[1], error);
        _exit(127);
    }

    ::close(stdoutPipe[1]);
    ::close(stderrPipe[1]);
    ::close(errorPipe[1]);

    try {
        readExecErrorPipe(errorPipe[0]);
    } catch (...) {
        ::close(stdoutPipe[0]);
        ::close(stderrPipe[0]);
        int status = 0;
        while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
        }
        throw;
    }

    std::thread stdoutReader(readPosixPipe, stdoutPipe[0], std::ref(standardOutput));
    std::thread stderrReader(readPosixPipe, stderrPipe[0], std::ref(standardError));

    int status = 0;
    pid_t waited;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);

    if (waited < 0) {
        const int error = errno;
        stdoutReader.join();
        stderrReader.join();
        throw std::system_error(error, std::generic_category(), "waitpid failed");
    }

    stdoutReader.join();
    stderrReader.join();
    return decodeWaitStatus(status);
#endif
}

std::string getHostName() {
#ifdef _WIN32
    DWORD length = MAX_COMPUTERNAME_LENGTH + 1;
    std::wstring buffer(static_cast<std::size_t>(length), L'\0');
    if (!GetComputerNameW(buffer.data(), &length)) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "GetComputerNameW failed");
    }
    buffer.resize(length);
    return wideToUtf8(buffer);
#else
    char buffer[256]{};
    if (gethostname(buffer, sizeof(buffer) - 1) != 0) {
        throw std::system_error(errno, std::generic_category(), "gethostname failed");
    }
    return std::string(buffer);
#endif
}

std::string getUserName() {
#ifdef _WIN32
    DWORD length = GetEnvironmentVariableW(L"USERNAME", nullptr, 0);
    if (length == 0) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "USERNAME is unavailable");
    }
    std::wstring value(static_cast<std::size_t>(length), L'\0');
    const DWORD copied = GetEnvironmentVariableW(L"USERNAME", value.data(), length);
    if (copied == 0 || copied >= length) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "reading USERNAME failed");
    }
    value.resize(copied);
    return wideToUtf8(value);
#else
    if (const char* user = std::getenv("USER")) {
        if (*user != '\0') return user;
    }
    if (const char* user = std::getenv("LOGNAME")) {
        if (*user != '\0') return user;
    }
    const passwd* entry = getpwuid(geteuid());
    if (entry != nullptr && entry->pw_name != nullptr) {
        return entry->pw_name;
    }
    throw std::runtime_error("cannot determine the current user");
#endif
}

bool updateProcessState(ManagedProcess& process, bool waitForExit) {
    if (process.finished) {
        return false;
    }
#ifdef _WIN32
    const DWORD waitResult = WaitForSingleObject(
        process.process, waitForExit ? INFINITE : 0
    );
    if (waitResult == WAIT_TIMEOUT) {
        return true;
    }
    if (waitResult != WAIT_OBJECT_0) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "waiting for child process failed");
    }
    DWORD exitCode = 0;
    if (!GetExitCodeProcess(process.process, &exitCode)) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "GetExitCodeProcess failed");
    }
    process.exitCode = static_cast<std::int32_t>(exitCode);
    process.finished = true;
    return false;
#else
    int status = 0;
    pid_t result;
    do {
        result = waitpid(process.pid, &status, waitForExit ? 0 : WNOHANG);
    } while (result < 0 && errno == EINTR);

    if (result == 0) {
        return true;
    }
    if (result < 0) {
        throw std::system_error(errno, std::generic_category(), "waitpid failed");
    }
    process.exitCode = decodeWaitStatus(status);
    process.finished = true;
    return false;
#endif
}

void closeManagedProcess(ManagedProcess& process) {
#ifdef _WIN32
    if (process.thread != nullptr) {
        CloseHandle(process.thread);
        process.thread = nullptr;
    }
    if (process.process != nullptr) {
        CloseHandle(process.process);
        process.process = nullptr;
    }
#else
    (void)process;
#endif
}

} // namespace

void registerRuntimeSystem(Runtime& runtime) {
    runtime.registerFunction("systemOsName", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemOsName");
        return safeSystemOperation<std::string>("systemOsName", std::string{}, [] { return getOSName(); });
    });

    runtime.registerFunction("systemOsVersion", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemOsVersion");
        return safeSystemOperation<std::string>("systemOsVersion", std::string{}, [] { return getOSVersion(); });
    });

    runtime.registerFunction("systemArchitecture", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemArchitecture");
        return safeSystemOperation<std::string>("systemArchitecture", std::string{}, [] { return getArchitecture(); });
    });

    runtime.registerFunction("systemHostName", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemHostName");
        return safeSystemOperation<std::string>("systemHostName", std::string{}, [] { return getHostName(); });
    });

    runtime.registerFunction("systemUserName", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemUserName");
        return safeSystemOperation<std::string>("systemUserName", std::string{}, [] { return getUserName(); });
    });

    runtime.registerFunction("systemTempDirectory", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemTempDirectory");
        return safeSystemOperation<std::string>("systemTempDirectory", std::string{}, [] {
            return fs::temp_directory_path().string();
        });
    });

    runtime.registerFunction("systemCpuCount", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemCpuCount");
        return safeSystemOperation<std::int32_t>("systemCpuCount", 1, [] {
            const unsigned int count = std::thread::hardware_concurrency();
            if (count == 0) return std::int32_t{1};
            return static_cast<std::int32_t>(std::min<unsigned int>(
                count, static_cast<unsigned int>(std::numeric_limits<std::int32_t>::max())
            ));
        });
    });

    runtime.registerFunction("systemIsWindows", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemIsWindows");
#ifdef _WIN32
        return true;
#else
        return false;
#endif
    });

    runtime.registerFunction("systemIsLinux", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemIsLinux");
#if defined(__linux__) && !defined(__ANDROID__)
        return true;
#else
        return false;
#endif
    });

    runtime.registerFunction("systemIsAndroid", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemIsAndroid");
#ifdef __ANDROID__
        return true;
#else
        return false;
#endif
    });

    runtime.registerFunction("systemRunProcess", [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 2, "systemRunProcess");
        const std::string program = getStringArgument(arguments, 0, "systemRunProcess");
        const std::vector<std::string> processArguments = getStringArrayArgument(vm, arguments, 1, "systemRunProcess");
        return safeSystemOperation<std::int32_t>("systemRunProcess", -1, [&] {
            lastProcessStdout.clear();
            lastProcessStderr.clear();
            lastProcessExitCode = -1;
            lastProcessExitCode = runProcessWithCapture(
                program, processArguments, lastProcessStdout, lastProcessStderr
            );
            return lastProcessExitCode;
        });
    });

    runtime.registerFunction("systemLastProcessExitCode", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemLastProcessExitCode");
        return lastProcessExitCode;
    });

    runtime.registerFunction("systemLastProcessStdout", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemLastProcessStdout");
        return lastProcessStdout;
    });

    runtime.registerFunction("systemLastProcessStderr", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemLastProcessStderr");
        return lastProcessStderr;
    });

    runtime.registerFunction("systemStartProcess", [](VM& vm, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 2, "systemStartProcess");
        const std::string program = getStringArgument(arguments, 0, "systemStartProcess");
        const std::vector<std::string> processArguments = getStringArrayArgument(vm, arguments, 1, "systemStartProcess");
        return safeSystemOperation<std::int32_t>("systemStartProcess", -1, [&] {
#ifdef _WIN32
            if (program.empty()) throw std::runtime_error("program cannot be empty");
            std::wstring commandLine = makeWindowsCommandLine(program, processArguments);
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION info{};
            if (!CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, FALSE, 0,
                                nullptr, nullptr, &startup, &info)) {
                throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "CreateProcessW failed");
            }
            const std::int32_t id = checkedProcessId(info.dwProcessId);
            ManagedProcess state;
            state.process = info.hProcess;
            state.thread = info.hThread;
            const auto inserted = managedProcesses.emplace(id, state);
            if (!inserted.second) {
                closeManagedProcess(state);
                throw std::runtime_error("process id is already being tracked");
            }
            return id;
#else
            const pid_t pid = startPosixProcess(program, processArguments);
            const std::int32_t id = checkedProcessId(pid);
            ManagedProcess state;
            state.pid = pid;
            const auto inserted = managedProcesses.emplace(id, state);
            if (!inserted.second) {
                kill(pid, SIGTERM);
                throw std::runtime_error("process id is already being tracked");
            }
            return id;
#endif
        });
    });

    runtime.registerFunction("systemIsProcessRunning", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 1, "systemIsProcessRunning");
        const std::int32_t id = getIntArgument(arguments, 0, "systemIsProcessRunning");
        return safeSystemOperation<bool>("systemIsProcessRunning", false, [&] {
            const auto iterator = managedProcesses.find(id);
            if (iterator == managedProcesses.end()) throw std::runtime_error("unknown process id");
            return updateProcessState(iterator->second, false);
        });
    });

    runtime.registerFunction("systemWaitProcess", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 1, "systemWaitProcess");
        const std::int32_t id = getIntArgument(arguments, 0, "systemWaitProcess");
        return safeSystemOperation<std::int32_t>("systemWaitProcess", -1, [&] {
            const auto iterator = managedProcesses.find(id);
            if (iterator == managedProcesses.end()) throw std::runtime_error("unknown process id");
            updateProcessState(iterator->second, true);
            const std::int32_t exitCode = iterator->second.exitCode;
            closeManagedProcess(iterator->second);
            managedProcesses.erase(iterator);
            return exitCode;
        });
    });

    runtime.registerFunction("systemTerminateProcess", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 1, "systemTerminateProcess");
        const std::int32_t id = getIntArgument(arguments, 0, "systemTerminateProcess");
        return safeSystemOperation<bool>("systemTerminateProcess", false, [&] {
            const auto iterator = managedProcesses.find(id);
            if (iterator == managedProcesses.end()) throw std::runtime_error("unknown process id");
            ManagedProcess& process = iterator->second;
            if (process.finished) throw std::runtime_error("process has already finished");
#ifdef _WIN32
            if (!TerminateProcess(process.process, 1)) {
                throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "TerminateProcess failed");
            }
#else
            if (kill(process.pid, SIGTERM) != 0) {
                throw std::system_error(errno, std::generic_category(), "kill failed");
            }
#endif
            return true;
        });
    });

    runtime.registerFunction("systemProcessId", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemProcessId");
        return safeSystemOperation<std::int32_t>("systemProcessId", -1, [] {
#ifdef _WIN32
            return checkedProcessId(GetCurrentProcessId());
#else
            return checkedProcessId(getpid());
#endif
        });
    });

    runtime.registerFunction("systemParentProcessId", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemParentProcessId");
        return safeSystemOperation<std::int32_t>("systemParentProcessId", -1, [] {
#ifdef _WIN32
            const DWORD currentProcessId = GetCurrentProcessId();
            HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            if (snapshot == INVALID_HANDLE_VALUE) {
                throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "CreateToolhelp32Snapshot failed");
            }
            PROCESSENTRY32W entry{};
            entry.dwSize = sizeof(entry);
            std::int32_t parent = -1;
            if (Process32FirstW(snapshot, &entry)) {
                do {
                    if (entry.th32ProcessID == currentProcessId) {
                        parent = checkedProcessId(entry.th32ParentProcessID);
                        break;
                    }
                } while (Process32NextW(snapshot, &entry));
            }
            CloseHandle(snapshot);
            if (parent < 0) throw std::runtime_error("cannot determine parent process id");
            return parent;
#else
            return checkedProcessId(getppid());
#endif
        });
    });

    runtime.registerFunction("systemSleep", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 1, "systemSleep");
        const std::int32_t milliseconds = getIntArgument(arguments, 0, "systemSleep");
        return safeSystemOperation<NullValue>("systemSleep", NullValue{}, [milliseconds] {
            if (milliseconds < 0) throw std::runtime_error("milliseconds cannot be negative");
            std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
            return NullValue{};
        });
    });

    runtime.registerFunction("systemLastError", [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
        checkArgumentCount(arguments, 0, "systemLastError");
        return lastSystemError;
    });
}
