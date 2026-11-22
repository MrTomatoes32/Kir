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

    using SocketHandle = SOCKET;
    using SocketLength = int;

    constexpr SocketHandle INVALID_SOCKET_HANDLE = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <cerrno>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/time.h>
    #include <unistd.h>

    using SocketHandle = int;
    using SocketLength = socklen_t;

    constexpr SocketHandle INVALID_SOCKET_HANDLE = -1;
#endif

namespace {

struct UdpEntry {
    SocketHandle socket = INVALID_SOCKET_HANDLE;
    bool open = false;
    std::string senderAddress;
    std::int32_t senderPort = -1;
    std::mutex mutex;

    explicit UdpEntry(SocketHandle value)
        : socket(value), open(value != INVALID_SOCKET_HANDLE) {}

    ~UdpEntry() {
        closeSocket();
    }

    UdpEntry(const UdpEntry&) = delete;
    UdpEntry& operator=(const UdpEntry&) = delete;

    void closeSocket() {
        std::lock_guard lock(mutex);

        if (!open) {
            return;
        }

#ifdef _WIN32
        closesocket(socket);
#else
        close(socket);
#endif

        socket = INVALID_SOCKET_HANDLE;
        open = false;
    }
};

std::mutex handlesMutex;
std::unordered_map<std::int64_t, std::shared_ptr<UdpEntry>> sockets;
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
        throw std::runtime_error("UDP handle limit reached");
    }

    return nextHandle++;
}

std::shared_ptr<UdpEntry> getEntry(
    std::int64_t handle,
    const char* name
) {
    std::lock_guard lock(handlesMutex);

    const auto it = sockets.find(handle);

    if (it == sockets.end()) {
        throw std::runtime_error(
            std::string(name) + ": invalid or closed handle"
        );
    }

    return it->second;
}

std::int64_t storeEntry(SocketHandle socket) {
    const auto handle = createHandle();
    auto entry = std::make_shared<UdpEntry>(socket);

    std::lock_guard lock(handlesMutex);
    sockets.emplace(handle, std::move(entry));

    return handle;
}

void closeNativeSocket(SocketHandle socket) {
#ifdef _WIN32
    closesocket(socket);
#else
    close(socket);
#endif
}

std::string numericAddress(const sockaddr* address, SocketLength length) {
    char host[NI_MAXHOST]{};

    if (getnameinfo(
        address,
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

std::int32_t addressPort(const sockaddr* address) {
    if (address->sa_family == AF_INET) {
        const auto* ipv4 =
            reinterpret_cast<const sockaddr_in*>(address);

        return ntohs(ipv4->sin_port);
    }

    if (address->sa_family == AF_INET6) {
        const auto* ipv6 =
            reinterpret_cast<const sockaddr_in6*>(address);

        return ntohs(ipv6->sin6_port);
    }

    return -1;
}

SocketHandle openSocket(
    const std::string& host,
    std::int32_t port
) {
    if (port < 0 || port > 65535) {
        return INVALID_SOCKET_HANDLE;
    }

    initializeSockets();

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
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

    SocketHandle result = INVALID_SOCKET_HANDLE;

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

        if (::bind(
            socket,
            address->ai_addr,
            static_cast<int>(address->ai_addrlen)
        ) == 0) {
            result = socket;
            break;
        }

        closeNativeSocket(socket);
    }

    freeaddrinfo(addresses);
    return result;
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

}

void registerRuntimeUDP(Runtime& runtime) {
    runtime.registerFunction(
        "udpOpen",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 2, "udpOpen");

            const auto& host =
                stringArgument(arguments, 0, "udpOpen");

            const auto port =
                intArgument(arguments, 1, "udpOpen");

            const SocketHandle socket = openSocket(host, port);

            if (socket == INVALID_SOCKET_HANDLE) {
                return KirSize{0};
            }

            return KirSize{storeEntry(socket)};
        }
    );

    runtime.registerFunction(
        "udpSend",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 4, "udpSend");

            const auto handle =
                sizeArgument(arguments, 0, "udpSend");

            const auto& host =
                stringArgument(arguments, 1, "udpSend");

            const auto port =
                intArgument(arguments, 2, "udpSend");

            const auto& data =
                stringArgument(arguments, 3, "udpSend");

            if (host.empty() || port < 1 || port > 65535) {
                return std::int64_t{0};
            }

            auto entry = getEntry(handle, "udpSend");
            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                throw std::runtime_error("udpSend: socket is closed");
            }

            addrinfo hints{};
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_DGRAM;
            hints.ai_protocol = IPPROTO_UDP;

            addrinfo* addresses = nullptr;
            const std::string service = std::to_string(port);

            if (getaddrinfo(
                host.c_str(),
                service.c_str(),
                &hints,
                &addresses
            ) != 0) {
                return std::int64_t{0};
            }

            std::int64_t sent = 0;

            for (
                addrinfo* address = addresses;
                address != nullptr;
                address = address->ai_next
            ) {

#ifdef _WIN32
                const int result = sendto(
                    entry->socket,
                    data.data(),
                    static_cast<int>(std::min(
                        data.size(),
                        static_cast<std::size_t>(
                            std::numeric_limits<int>::max()
                        )
                    )),
                    0,
                    address->ai_addr,
                    static_cast<int>(address->ai_addrlen)
                );
#else
                const ssize_t result = sendto(
                    entry->socket,
                    data.data(),
                    data.size(),
                    0,
                    address->ai_addr,
                    address->ai_addrlen
                );
#endif

                if (result >= 0) {
                    sent = result;
                    break;
                }
            }

            freeaddrinfo(addresses);
            return sent;
        }
    );

    runtime.registerFunction(
        "udpReceive",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 2, "udpReceive");

            const auto handle =
                sizeArgument(arguments, 0, "udpReceive");

            const auto maxBytes =
                sizeArgument(arguments, 1, "udpReceive");

            if (maxBytes == 0) {
                return std::string{};
            }

            auto entry = getEntry(handle, "udpReceive");
            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                throw std::runtime_error("udpReceive: socket is closed");
            }

            const std::size_t count = static_cast<std::size_t>(
                std::min<std::int64_t>(
                    maxBytes,
                    std::numeric_limits<int>::max()
                )
            );

            std::vector<char> buffer(count);
            sockaddr_storage sender{};

#ifdef _WIN32
            int senderLength = sizeof(sender);

            const int received = recvfrom(
                entry->socket,
                buffer.data(),
                static_cast<int>(buffer.size()),
                0,
                reinterpret_cast<sockaddr*>(&sender),
                &senderLength
            );
#else
            socklen_t senderLength = sizeof(sender);

            const ssize_t received = recvfrom(
                entry->socket,
                buffer.data(),
                buffer.size(),
                0,
                reinterpret_cast<sockaddr*>(&sender),
                &senderLength
            );
#endif

            if (received < 0) {
                return std::string{};
            }

            entry->senderAddress = numericAddress(
                reinterpret_cast<sockaddr*>(&sender),
                senderLength
            );

            entry->senderPort = addressPort(
                reinterpret_cast<sockaddr*>(&sender)
            );

            return std::string(
                buffer.data(),
                static_cast<std::size_t>(received)
            );
        }
    );

    runtime.registerFunction(
        "udpClose",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "udpClose");

            const auto handle =
                sizeArgument(arguments, 0, "udpClose");

            std::shared_ptr<UdpEntry> entry;

            {
                std::lock_guard lock(handlesMutex);

                const auto it = sockets.find(handle);

                if (it == sockets.end()) {
                    throw std::runtime_error(
                        "udpClose: invalid or closed handle"
                    );
                }

                entry = std::move(it->second);
                sockets.erase(it);
            }

            entry->closeSocket();
            return NullValue{};
        }
    );

    runtime.registerFunction(
        "udpIsOpen",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "udpIsOpen");

            const auto* value =
                std::get_if<KirSize>(&arguments.at(0));

            if (value == nullptr) {
                throw std::runtime_error(
                    "udpIsOpen expects a size handle"
                );
            }

            if (value->value <= 0) {
                return false;
            }

            std::shared_ptr<UdpEntry> entry;

            {
                std::lock_guard lock(handlesMutex);

                const auto it = sockets.find(value->value);

                if (it == sockets.end()) {
                    return false;
                }

                entry = it->second;
            }

            std::lock_guard lock(entry->mutex);
            return entry->open;
        }
    );

    runtime.registerFunction(
        "udpSetTimeout",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 2, "udpSetTimeout");

            const auto handle =
                sizeArgument(arguments, 0, "udpSetTimeout");

            const auto timeout =
                longArgument(arguments, 1, "udpSetTimeout");

            if (timeout < 0) {
                return false;
            }

            auto entry = getEntry(handle, "udpSetTimeout");
            std::lock_guard lock(entry->mutex);

            return entry->open &&
                setSocketTimeout(entry->socket, timeout);
        }
    );

    runtime.registerFunction(
        "udpLocalAddress",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "udpLocalAddress");

            auto entry = getEntry(
                sizeArgument(arguments, 0, "udpLocalAddress"),
                "udpLocalAddress"
            );

            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                return std::string{};
            }

            sockaddr_storage address{};

#ifdef _WIN32
            int length = sizeof(address);
#else
            socklen_t length = sizeof(address);
#endif

            if (getsockname(
                entry->socket,
                reinterpret_cast<sockaddr*>(&address),
                &length
            ) != 0) {
                return std::string{};
            }

            return numericAddress(
                reinterpret_cast<sockaddr*>(&address),
                length
            );
        }
    );

    runtime.registerFunction(
        "udpLocalPort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "udpLocalPort");

            auto entry = getEntry(
                sizeArgument(arguments, 0, "udpLocalPort"),
                "udpLocalPort"
            );

            std::lock_guard lock(entry->mutex);

            if (!entry->open) {
                return std::int32_t{-1};
            }

            sockaddr_storage address{};

#ifdef _WIN32
            int length = sizeof(address);
#else
            socklen_t length = sizeof(address);
#endif

            if (getsockname(
                entry->socket,
                reinterpret_cast<sockaddr*>(&address),
                &length
            ) != 0) {
                return std::int32_t{-1};
            }

            return addressPort(
                reinterpret_cast<sockaddr*>(&address)
            );
        }
    );

    runtime.registerFunction(
        "udpLastSenderAddress",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "udpLastSenderAddress");

            auto entry = getEntry(
                sizeArgument(arguments, 0, "udpLastSenderAddress"),
                "udpLastSenderAddress"
            );

            std::lock_guard lock(entry->mutex);
            return entry->senderAddress;
        }
    );

    runtime.registerFunction(
        "udpLastSenderPort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "udpLastSenderPort");

            auto entry = getEntry(
                sizeArgument(arguments, 0, "udpLastSenderPort"),
                "udpLastSenderPort"
            );

            std::lock_guard lock(entry->mutex);
            return entry->senderPort;
        }
    );
}