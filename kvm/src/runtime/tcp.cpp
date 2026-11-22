#include "runtime.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <mstcpip.h>
    using SocketHandle = SOCKET;
    constexpr SocketHandle INVALID_SOCKET_HANDLE = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/time.h>
    #include <unistd.h>
    using SocketHandle = int;
    constexpr SocketHandle INVALID_SOCKET_HANDLE = -1;
#endif

namespace {

struct TcpEntry {
    SocketHandle socket = INVALID_SOCKET_HANDLE;
    bool open = false;
    std::mutex mutex;

    explicit TcpEntry(SocketHandle value)
        : socket(value), open(value != INVALID_SOCKET_HANDLE) {}

    ~TcpEntry() {
        closeSocket();
    }

    TcpEntry(const TcpEntry&) = delete;
    TcpEntry& operator=(const TcpEntry&) = delete;

    void closeSocket() {
        std::lock_guard lock(mutex);

        if (!open) {
            return;
        }

#ifdef _WIN32
        shutdown(socket, SD_BOTH);
        closesocket(socket);
#else
        shutdown(socket, SHUT_RDWR);
        close(socket);
#endif

        socket = INVALID_SOCKET_HANDLE;
        open = false;
    }
};

std::mutex handlesMutex;

std::unordered_map<std::int64_t, std::shared_ptr<TcpEntry>> connections;
std::unordered_map<std::int64_t, std::shared_ptr<TcpEntry>> servers;

std::int64_t nextHandle = 1;

#ifdef _WIN32
std::once_flag winsockInitFlag;
int winsockInitResult = WSASYSNOTREADY;

void initializeSockets() {
    std::call_once(winsockInitFlag, [] {
        WSADATA data{};
        winsockInitResult = WSAStartup(MAKEWORD(2, 2), &data);
    });

    if (winsockInitResult != 0) {
        throw std::runtime_error("Cannot initialize Winsock");
    }
}
#else
void initializeSockets() {}
#endif

void checkArguments(
    const std::vector<RegisterValue>& arguments,
    std::size_t expected,
    const char* name
) {
    if (arguments.size() != expected) {
        throw std::runtime_error(
            std::string(name) + " expects " +
            std::to_string(expected) + " argument(s)"
        );
    }
}

const std::string& stringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* name
) {
    const auto* value =
        std::get_if<std::string>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(name) + " expects a string argument"
        );
    }

    return *value;
}

std::int64_t sizeArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* name
) {
    const auto* value =
        std::get_if<KirSize>(&arguments.at(index));

    if (value == nullptr || value->value <= 0) {
        throw std::runtime_error(
            std::string(name) + " expects a valid size handle"
        );
    }

    return value->value;
}

std::int32_t intArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* name
) {
    const auto* value =
        std::get_if<std::int32_t>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(name) + " expects an int argument"
        );
    }

    return *value;
}

std::int64_t longArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* name
) {
    const auto* value =
        std::get_if<std::int64_t>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(name) + " expects a long argument"
        );
    }

    return *value;
}

std::int64_t createHandle() {
    std::lock_guard lock(handlesMutex);

    if (
        nextHandle <= 0 ||
        nextHandle == std::numeric_limits<std::int64_t>::max()
    ) {
        throw std::runtime_error("TCP handle limit reached");
    }

    return nextHandle++;
}

std::shared_ptr<TcpEntry> getEntry(
    std::unordered_map<std::int64_t, std::shared_ptr<TcpEntry>>& collection,
    std::int64_t handle,
    const char* name
) {
    std::lock_guard lock(handlesMutex);

    const auto it = collection.find(handle);

    if (it == collection.end()) {
        throw std::runtime_error(
            std::string(name) + ": invalid or closed handle"
        );
    }

    return it->second;
}

std::shared_ptr<TcpEntry> getConnection(
    std::int64_t handle,
    const char* name
) {
    return getEntry(connections, handle, name);
}

std::shared_ptr<TcpEntry> getServer(
    std::int64_t handle,
    const char* name
) {
    return getEntry(servers, handle, name);
}

std::int64_t storeEntry(
    std::unordered_map<std::int64_t, std::shared_ptr<TcpEntry>>& collection,
    SocketHandle socket
) {
    const std::int64_t handle = createHandle();

    auto entry = std::make_shared<TcpEntry>(socket);

    std::lock_guard lock(handlesMutex);
    collection.emplace(handle, std::move(entry));

    return handle;
}

bool setNonBlocking(
    SocketHandle socket,
    bool enabled
) {
#ifdef _WIN32
    u_long mode = enabled ? 1UL : 0UL;
    return ioctlsocket(socket, FIONBIO, &mode) == 0;
#else
    const int flags = fcntl(socket, F_GETFL, 0);

    if (flags < 0) {
        return false;
    }

    const int updated = enabled
        ? flags | O_NONBLOCK
        : flags & ~O_NONBLOCK;

    return fcntl(socket, F_SETFL, updated) == 0;
#endif
}

bool waitForConnect(
    SocketHandle socket,
    std::int64_t timeout
) {
    fd_set writeSet;
    FD_ZERO(&writeSet);
    FD_SET(socket, &writeSet);

    fd_set errorSet;
    FD_ZERO(&errorSet);
    FD_SET(socket, &errorSet);

    timeval value{};
    timeval* timeoutPointer = nullptr;

    if (timeout >= 0) {
        value.tv_sec = static_cast<long>(timeout / 1000);
        value.tv_usec = static_cast<long>((timeout % 1000) * 1000);
        timeoutPointer = &value;
    }

#ifdef _WIN32
    const int result = select(
        0,
        nullptr,
        &writeSet,
        &errorSet,
        timeoutPointer
    );
#else
    const int result = select(
        socket + 1,
        nullptr,
        &writeSet,
        &errorSet,
        timeoutPointer
    );
#endif

    if (result <= 0 || FD_ISSET(socket, &errorSet)) {
        return false;
    }

    int error = 0;
#ifdef _WIN32
    int length = sizeof(error);
#else
    socklen_t length = sizeof(error);
#endif

    return getsockopt(
        socket,
        SOL_SOCKET,
        SO_ERROR,
        reinterpret_cast<char*>(&error),
        &length
    ) == 0 && error == 0;
}

bool setSocketTimeout(
    SocketHandle socket,
    std::int64_t milliseconds
) {
    if (milliseconds < 0) {
        return false;
    }

#ifdef _WIN32
    const DWORD timeout = static_cast<DWORD>(
        std::min<std::int64_t>(
            milliseconds,
            std::numeric_limits<DWORD>::max()
        )
    );

    return
        setsockopt(
            socket,
            SOL_SOCKET,
            SO_RCVTIMEO,
            reinterpret_cast<const char*>(&timeout),
            sizeof(timeout)
        ) == 0 &&
        setsockopt(
            socket,
            SOL_SOCKET,
            SO_SNDTIMEO,
            reinterpret_cast<const char*>(&timeout),
            sizeof(timeout)
        ) == 0;
#else
    timeval timeout{};

    timeout.tv_sec = static_cast<time_t>(milliseconds / 1000);
    timeout.tv_usec = static_cast<suseconds_t>(
        (milliseconds % 1000) * 1000
    );

    return
        setsockopt(
            socket,
            SOL_SOCKET,
            SO_RCVTIMEO,
            &timeout,
            sizeof(timeout)
        ) == 0 &&
        setsockopt(
            socket,
            SOL_SOCKET,
            SO_SNDTIMEO,
            &timeout,
            sizeof(timeout)
        ) == 0;
#endif
}

std::string socketAddress(
    SocketHandle socket,
    bool remote,
    bool wantPort
) {
    sockaddr_storage address{};

#ifdef _WIN32
    int length = sizeof(address);
#else
    socklen_t length = sizeof(address);
#endif

    const int result = remote
        ? getpeername(
            socket,
            reinterpret_cast<sockaddr*>(&address),
            &length
        )
        : getsockname(
            socket,
            reinterpret_cast<sockaddr*>(&address),
            &length
        );

    if (result != 0) {
        return wantPort ? "-1" : std::string{};
    }

    if (wantPort) {
        if (address.ss_family == AF_INET) {
            const auto* ipv4 =
                reinterpret_cast<const sockaddr_in*>(&address);

            return std::to_string(ntohs(ipv4->sin_port));
        }

        if (address.ss_family == AF_INET6) {
            const auto* ipv6 =
                reinterpret_cast<const sockaddr_in6*>(&address);

            return std::to_string(ntohs(ipv6->sin6_port));
        }

        return "-1";
    }

    char host[NI_MAXHOST]{};

    if (getnameinfo(
        reinterpret_cast<sockaddr*>(&address),
        length,
        host,
        sizeof(host),
        nullptr,
        0,
        NI_NUMERICHOST
    ) != 0) {
        return {};
    }

    return host;
}

bool isConnected(SocketHandle socket) {
    char value = 0;

#ifdef _WIN32
    const int result = recv(socket, &value, 1, MSG_PEEK);
    if (result > 0) {
        return true;
    }

    if (result == 0) {
        return false;
    }

    const int error = WSAGetLastError();

    return
        error == WSAEWOULDBLOCK ||
        error == WSAEINTR ||
        error == WSAETIMEDOUT;
#else
    const ssize_t result = recv(
        socket,
        &value,
        1,
        MSG_PEEK | MSG_DONTWAIT
    );

    if (result > 0) {
        return true;
    }

    if (result == 0) {
        return false;
    }

    return
        errno == EAGAIN ||
        errno == EWOULDBLOCK ||
        errno == EINTR;
#endif
}

SocketHandle connectSocket(
    const std::string& host,
    std::int32_t port,
    std::int64_t timeout
) {
    if (host.empty() || port < 1 || port > 65535 || timeout < 0) {
        return INVALID_SOCKET_HANDLE;
    }

    initializeSockets();

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* addresses = nullptr;

    const std::string service = std::to_string(port);

    if (getaddrinfo(
        host.c_str(),
        service.c_str(),
        &hints,
        &addresses
    ) != 0) {
        return INVALID_SOCKET_HANDLE;
    }

    SocketHandle connected = INVALID_SOCKET_HANDLE;

    for (
        addrinfo* address = addresses;
        address != nullptr;
        address = address->ai_next
    ) {
        SocketHandle socket = ::socket(
            address->ai_family,
            address->ai_socktype,
            address->ai_protocol
        );

        if (socket == INVALID_SOCKET_HANDLE) {
            continue;
        }

        bool success = false;

        if (timeout == 0) {
            success = ::connect(
                socket,
                address->ai_addr,
                static_cast<int>(address->ai_addrlen)
            ) == 0;
        }
        else {
            if (setNonBlocking(socket, true)) {
                const int result = ::connect(
                    socket,
                    address->ai_addr,
                    static_cast<int>(address->ai_addrlen)
                );

                if (result == 0) {
                    success = true;
                }
                else {
#ifdef _WIN32
                    const int error = WSAGetLastError();

                    if (
                        error == WSAEWOULDBLOCK ||
                        error == WSAEINPROGRESS ||
                        error == WSAEALREADY
                    ) {
                        success = waitForConnect(socket, timeout);
                    }
#else
                    if (errno == EINPROGRESS) {
                        success = waitForConnect(socket, timeout);
                    }
#endif
                }

                if (success && !setNonBlocking(socket, false)) {
                    success = false;
                }
            }
        }

        if (success) {
            connected = socket;
            break;
        }

#ifdef _WIN32
        closesocket(socket);
#else
        close(socket);
#endif
    }

    freeaddrinfo(addresses);
    return connected;
}

SocketHandle listenSocket(
    const std::string& host,
    std::int32_t port,
    std::int32_t backlog
) {
    if (
        port < 0 ||
        port > 65535 ||
        backlog < 1
    ) {
        return INVALID_SOCKET_HANDLE;
    }

    initializeSockets();

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    addrinfo* addresses = nullptr;

    const std::string service = std::to_string(port);
    const char* hostname = host.empty() ? nullptr : host.c_str();

    if (getaddrinfo(
        hostname,
        service.c_str(),
        &hints,
        &addresses
    ) != 0) {
        return INVALID_SOCKET_HANDLE;
    }

    SocketHandle listener = INVALID_SOCKET_HANDLE;

    for (
        addrinfo* address = addresses;
        address != nullptr;
        address = address->ai_next
    ) {
        SocketHandle socket = ::socket(
            address->ai_family,
            address->ai_socktype,
            address->ai_protocol
        );

        if (socket == INVALID_SOCKET_HANDLE) {
            continue;
        }

        int reuse = 1;

        setsockopt(
            socket,
            SOL_SOCKET,
            SO_REUSEADDR,
            reinterpret_cast<const char*>(&reuse),
            sizeof(reuse)
        );

        if (
            ::bind(
                socket,
                address->ai_addr,
                static_cast<int>(address->ai_addrlen)
            ) == 0 &&
            ::listen(socket, backlog) == 0
        ) {
            listener = socket;
            break;
        }

#ifdef _WIN32
        closesocket(socket);
#else
        close(socket);
#endif
    }

    freeaddrinfo(addresses);
    return listener;
}

}

void registerRuntimeTCP(Runtime& runtime) {
    runtime.registerFunction(
        "tcpConnect",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 3, "tcpConnect");

            const std::string& host =
                stringArgument(arguments, 0, "tcpConnect");

            const std::int32_t port =
                intArgument(arguments, 1, "tcpConnect");

            const std::int64_t timeout =
                longArgument(arguments, 2, "tcpConnect");

            const SocketHandle socket =
                connectSocket(host, port, timeout);

            if (socket == INVALID_SOCKET_HANDLE) {
                return KirSize{0};
            }

            return KirSize{
                storeEntry(connections, socket)
            };
        }
    );

    runtime.registerFunction(
        "tcpRead",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 2, "tcpRead");

            const auto handle =
                sizeArgument(arguments, 0, "tcpRead");

            const auto maxBytes =
                sizeArgument(arguments, 1, "tcpRead");

            if (maxBytes == 0) {
                return std::string{};
            }

            auto entry = getConnection(handle, "tcpRead");
            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                throw std::runtime_error("tcpRead: socket is closed");
            }

            const std::size_t count = static_cast<std::size_t>(
                std::min<std::int64_t>(
                    maxBytes,
                    std::numeric_limits<int>::max()
                )
            );

            std::vector<char> buffer(count);

#ifdef _WIN32
            const int received = recv(
                entry->socket,
                buffer.data(),
                static_cast<int>(buffer.size()),
                0
            );
#else
            const ssize_t received = recv(
                entry->socket,
                buffer.data(),
                buffer.size(),
                0
            );
#endif

            if (received < 0) {
                return std::string{};
            }

            return std::string(
                buffer.data(),
                static_cast<std::size_t>(received)
            );
        }
    );

    runtime.registerFunction(
        "tcpWrite",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 2, "tcpWrite");

            const auto handle =
                sizeArgument(arguments, 0, "tcpWrite");

            const std::string& data =
                stringArgument(arguments, 1, "tcpWrite");

            auto entry = getConnection(handle, "tcpWrite");
            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                throw std::runtime_error("tcpWrite: socket is closed");
            }

            if (data.empty()) {
                return std::int64_t{0};
            }

            const std::size_t count = std::min(
                data.size(),
                static_cast<std::size_t>(
                    std::numeric_limits<int>::max()
                )
            );

#ifdef _WIN32
            const int sent = send(
                entry->socket,
                data.data(),
                static_cast<int>(count),
                0
            );
#else
            #ifdef MSG_NOSIGNAL
                constexpr int sendFlags = MSG_NOSIGNAL;
            #else
                constexpr int sendFlags = 0;
                #ifdef SO_NOSIGPIPE
                    int enabled = 1;
                    setsockopt(
                        entry->socket,
                        SOL_SOCKET,
                        SO_NOSIGPIPE,
                        &enabled,
                        sizeof(enabled)
                    );
                #endif
            #endif

            const ssize_t sent = send(
                entry->socket,
                data.data(),
                count,
                sendFlags
            );
#endif

            return static_cast<std::int64_t>(
                sent < 0 ? 0 : sent
            );
        }
    );

    runtime.registerFunction(
        "tcpClose",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpClose");

            const auto handle =
                sizeArgument(arguments, 0, "tcpClose");

            std::shared_ptr<TcpEntry> entry;

            {
                std::lock_guard lock(handlesMutex);

                const auto it = connections.find(handle);

                if (it == connections.end()) {
                    throw std::runtime_error(
                        "tcpClose: invalid or closed handle"
                    );
                }

                entry = std::move(it->second);
                connections.erase(it);
            }

            entry->closeSocket();
            return NullValue{};
        }
    );

    runtime.registerFunction(
        "tcpIsConnected",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpIsConnected");

            auto entry = getConnection(
                sizeArgument(arguments, 0, "tcpIsConnected"),
                "tcpIsConnected"
            );

            std::lock_guard lock(entry->mutex);

            return entry->open && isConnected(entry->socket);
        }
    );

    runtime.registerFunction(
        "tcpSetTimeout",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 2, "tcpSetTimeout");

            const auto handle =
                sizeArgument(arguments, 0, "tcpSetTimeout");

            const auto timeout =
                longArgument(arguments, 1, "tcpSetTimeout");

            if (timeout < 0) {
                return false;
            }

            auto entry = getConnection(handle, "tcpSetTimeout");
            std::lock_guard lock(entry->mutex);

            return entry->open &&
                setSocketTimeout(entry->socket, timeout);
        }
    );

    runtime.registerFunction(
        "tcpLocalAddress",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpLocalAddress");

            auto entry = getConnection(
                sizeArgument(arguments, 0, "tcpLocalAddress"),
                "tcpLocalAddress"
            );

            std::lock_guard lock(entry->mutex);

            return entry->open
                ? socketAddress(entry->socket, false, false)
                : std::string{};
        }
    );

    runtime.registerFunction(
        "tcpLocalPort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpLocalPort");

            auto entry = getConnection(
                sizeArgument(arguments, 0, "tcpLocalPort"),
                "tcpLocalPort"
            );

            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                return std::int32_t{-1};
            }

            const std::string port =
                socketAddress(entry->socket, false, true);

            try {
                return static_cast<std::int32_t>(std::stoi(port));
            }
            catch (...) {
                return std::int32_t{-1};
            }
        }
    );

    runtime.registerFunction(
        "tcpRemoteAddress",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpRemoteAddress");

            auto entry = getConnection(
                sizeArgument(arguments, 0, "tcpRemoteAddress"),
                "tcpRemoteAddress"
            );

            std::lock_guard lock(entry->mutex);

            return entry->open
                ? socketAddress(entry->socket, true, false)
                : std::string{};
        }
    );

    runtime.registerFunction(
        "tcpRemotePort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpRemotePort");

            auto entry = getConnection(
                sizeArgument(arguments, 0, "tcpRemotePort"),
                "tcpRemotePort"
            );

            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                return std::int32_t{-1};
            }

            const std::string port =
                socketAddress(entry->socket, true, true);

            try {
                return static_cast<std::int32_t>(std::stoi(port));
            }
            catch (...) {
                return std::int32_t{-1};
            }
        }
    );

    runtime.registerFunction(
        "tcpListen",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 3, "tcpListen");

            const std::string& host =
                stringArgument(arguments, 0, "tcpListen");

            const std::int32_t port =
                intArgument(arguments, 1, "tcpListen");

            const std::int32_t backlog =
                intArgument(arguments, 2, "tcpListen");

            const SocketHandle socket =
                listenSocket(host, port, backlog);

            if (socket == INVALID_SOCKET_HANDLE) {
                return KirSize{0};
            }

            return KirSize{
                storeEntry(servers, socket)
            };
        }
    );

    runtime.registerFunction(
        "tcpAccept",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpAccept");

            auto server = getServer(
                sizeArgument(arguments, 0, "tcpAccept"),
                "tcpAccept"
            );

            SocketHandle accepted = INVALID_SOCKET_HANDLE;

            {
                std::lock_guard lock(server->mutex);

                if (!server->open) {
                    throw std::runtime_error(
                        "tcpAccept: server is closed"
                    );
                }

                accepted = ::accept(
                    server->socket,
                    nullptr,
                    nullptr
                );
            }

            if (accepted == INVALID_SOCKET_HANDLE) {
                return KirSize{0};
            }

            return KirSize{
                storeEntry(connections, accepted)
            };
        }
    );

    runtime.registerFunction(
        "tcpServerClose",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpServerClose");

            const auto handle =
                sizeArgument(arguments, 0, "tcpServerClose");

            std::shared_ptr<TcpEntry> entry;

            {
                std::lock_guard lock(handlesMutex);

                const auto it = servers.find(handle);

                if (it == servers.end()) {
                    throw std::runtime_error(
                        "tcpServerClose: invalid or closed handle"
                    );
                }

                entry = std::move(it->second);
                servers.erase(it);
            }

            entry->closeSocket();
            return NullValue{};
        }
    );

    runtime.registerFunction(
        "tcpServerIsOpen",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpServerIsOpen");

            auto entry = getServer(
                sizeArgument(arguments, 0, "tcpServerIsOpen"),
                "tcpServerIsOpen"
            );

            std::lock_guard lock(entry->mutex);
            return entry->open;
        }
    );

    runtime.registerFunction(
        "tcpServerLocalAddress",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpServerLocalAddress");

            auto entry = getServer(
                sizeArgument(arguments, 0, "tcpServerLocalAddress"),
                "tcpServerLocalAddress"
            );

            std::lock_guard lock(entry->mutex);

            return entry->open
                ? socketAddress(entry->socket, false, false)
                : std::string{};
        }
    );

    runtime.registerFunction(
        "tcpServerLocalPort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "tcpServerLocalPort");

            auto entry = getServer(
                sizeArgument(arguments, 0, "tcpServerLocalPort"),
                "tcpServerLocalPort"
            );

            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                return std::int32_t{-1};
            }

            const std::string port =
                socketAddress(entry->socket, false, true);

            try {
                return static_cast<std::int32_t>(std::stoi(port));
            }
            catch (...) {
                return std::int32_t{-1};
            }
        }
    );
}