#include "runtime.hpp"

#include <cctype>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using DnsLength = int;
#else
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    using DnsLength = socklen_t;
#endif

namespace {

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

bool isIPAddress(const std::string& value) {
    sockaddr_in ipv4{};

    if (inet_pton(AF_INET, value.c_str(), &ipv4.sin_addr) == 1) {
        return true;
    }

    sockaddr_in6 ipv6{};

    return inet_pton(AF_INET6, value.c_str(), &ipv6.sin6_addr) == 1;
}

bool isValidDomainName(const std::string& host) {
    if (host.empty() || host.size() > 253) {
        return false;
    }

    if (isIPAddress(host)) {
        return true;
    }

    std::size_t start = 0;
    const std::size_t length =
        host.back() == '.' ? host.size() - 1 : host.size();

    if (length == 0) {
        return false;
    }

    while (start < length) {
        const auto end = host.find('.', start);

        const std::size_t labelEnd =
            end == std::string::npos || end > length
                ? length
                : end;

        const std::size_t labelLength = labelEnd - start;

        if (labelLength == 0 || labelLength > 63) {
            return false;
        }

        if (
            host[start] == '-' ||
            host[labelEnd - 1] == '-'
        ) {
            return false;
        }

        for (std::size_t i = start; i < labelEnd; ++i) {
            const unsigned char c =
                static_cast<unsigned char>(host[i]);

            if (
                !std::isalnum(c) &&
                c != '-'
            ) {
                return false;
            }
        }

        start = labelEnd + 1;
    }

    return true;
}

std::string resolveAddress(
    const std::string& host,
    int family
) {
    if (host.empty()) {
        return {};
    }

    initializeSockets();

    addrinfo hints{};
    hints.ai_family = family;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* addresses = nullptr;

    if (getaddrinfo(
        host.c_str(),
        nullptr,
        &hints,
        &addresses
    ) != 0) {
        return {};
    }

    std::string result;

    for (
        addrinfo* address = addresses;
        address != nullptr;
        address = address->ai_next
    ) {
        char buffer[INET6_ADDRSTRLEN]{};

        const void* source = nullptr;

        if (address->ai_family == AF_INET) {
            const auto* ipv4 =
                reinterpret_cast<const sockaddr_in*>(
                    address->ai_addr
                );

            source = &ipv4->sin_addr;
        }
        else if (address->ai_family == AF_INET6) {
            const auto* ipv6 =
                reinterpret_cast<const sockaddr_in6*>(
                    address->ai_addr
                );

            source = &ipv6->sin6_addr;
        }
        else {
            continue;
        }

        if (inet_ntop(
            address->ai_family,
            source,
            buffer,
            sizeof(buffer)
        ) != nullptr) {
            result = buffer;
            break;
        }
    }

    freeaddrinfo(addresses);
    return result;
}

std::string reverseLookup(const std::string& address) {
    if (address.empty()) {
        return {};
    }

    initializeSockets();

    sockaddr_storage storage{};
    DnsLength length = 0;

    auto* ipv4 = reinterpret_cast<sockaddr_in*>(&storage);

    if (inet_pton(AF_INET, address.c_str(), &ipv4->sin_addr) == 1) {
        ipv4->sin_family = AF_INET;
        length = sizeof(sockaddr_in);
    }
    else {
        auto* ipv6 = reinterpret_cast<sockaddr_in6*>(&storage);

        if (
            inet_pton(AF_INET6, address.c_str(), &ipv6->sin6_addr) != 1
        ) {
            return {};
        }

        ipv6->sin6_family = AF_INET6;
        length = sizeof(sockaddr_in6);
    }

    char hostname[NI_MAXHOST]{};

    if (getnameinfo(
        reinterpret_cast<sockaddr*>(&storage),
        length,
        hostname,
        sizeof(hostname),
        nullptr,
        0,
        NI_NAMEREQD
    ) != 0) {
        return {};
    }

    return hostname;
}

}

void registerRuntimeDNS(Runtime& runtime) {
    runtime.registerFunction(
        "dnsResolve",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "dnsResolve");

            return resolveAddress(
                stringArgument(arguments, 0, "dnsResolve"),
                AF_UNSPEC
            );
        }
    );

    runtime.registerFunction(
        "dnsResolveIPv4",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "dnsResolveIPv4");

            return resolveAddress(
                stringArgument(arguments, 0, "dnsResolveIPv4"),
                AF_INET
            );
        }
    );

    runtime.registerFunction(
        "dnsResolveIPv6",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "dnsResolveIPv6");

            return resolveAddress(
                stringArgument(arguments, 0, "dnsResolveIPv6"),
                AF_INET6
            );
        }
    );

    runtime.registerFunction(
        "dnsReverseLookup",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "dnsReverseLookup");

            return reverseLookup(
                stringArgument(arguments, 0, "dnsReverseLookup")
            );
        }
    );

    runtime.registerFunction(
        "dnsIsValidName",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "dnsIsValidName");

            return isValidDomainName(
                stringArgument(arguments, 0, "dnsIsValidName")
            );
        }
    );

    runtime.registerFunction(
        "dnsIsResolvable",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArguments(arguments, 1, "dnsIsResolvable");

            const auto& host =
                stringArgument(arguments, 0, "dnsIsResolvable");

            if (!isValidDomainName(host)) {
                return false;
            }

            return
                !resolveAddress(host, AF_INET).empty() ||
                !resolveAddress(host, AF_INET6).empty();
        }
    );
}