#include "runtime.hpp"

#include <curl/curl.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

#if LIBCURL_VERSION_NUM >= 0x080800
constexpr unsigned int URL_GET_FLAGS = CURLU_GET_EMPTY;
#else
constexpr unsigned int URL_GET_FLAGS = 0;
#endif

struct UrlEntry {
    CURLU* url = nullptr;
    std::mutex mutex;

    UrlEntry() : url(curl_url()) {
        if (url == nullptr) {
            throw std::runtime_error("Failed to create URL handle");
        }
    }

    ~UrlEntry() {
        if (url != nullptr) {
            curl_url_cleanup(url);
        }
    }

    UrlEntry(const UrlEntry&) = delete;
    UrlEntry& operator=(const UrlEntry&) = delete;
};

std::mutex handlesMutex;
std::unordered_map<std::int64_t, std::shared_ptr<UrlEntry>> handles;
std::int64_t nextHandle = 1;

void checkArgumentCount(
    const std::vector<RegisterValue>& arguments,
    std::size_t expected,
    const char* functionName
) {
    if (arguments.size() != expected) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects " + std::to_string(expected) +
            " argument(s), received " +
            std::to_string(arguments.size())
        );
    }
}

const std::string& stringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::string>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a string at argument " +
            std::to_string(index)
        );
    }

    return *value;
}

std::int64_t sizeArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<KirSize>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects size at argument " +
            std::to_string(index)
        );
    }

    if (value->value < 0) {
        throw std::runtime_error(
            std::string(functionName) +
            " received a negative size"
        );
    }

    return value->value;
}

std::int32_t intArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<std::int32_t>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects int at argument " +
            std::to_string(index)
        );
    }

    return *value;
}

bool boolArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    const auto* value =
        std::get_if<bool>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects bool at argument " +
            std::to_string(index)
        );
    }

    return *value;
}

std::shared_ptr<UrlEntry> findHandle(std::int64_t handle) {
    std::lock_guard lock(handlesMutex);

    const auto it = handles.find(handle);
    if (it == handles.end()) {
        return {};
    }

    return it->second;
}

template <typename Function>
auto withUrl(
    std::int64_t handle,
    Function&& function
) -> decltype(function(static_cast<CURLU*>(nullptr))) {
    const auto entry = findHandle(handle);

    if (!entry) {
        throw std::runtime_error("Invalid or closed URL handle");
    }

    std::lock_guard lock(entry->mutex);
    return function(entry->url);
}

std::string getPart(
    CURLU* url,
    CURLUPart part
) {
    char* raw = nullptr;
    const CURLUcode result =
        curl_url_get(url, part, &raw, URL_GET_FLAGS);

    if (result != CURLUE_OK || raw == nullptr) {
        return {};
    }

    std::string value(raw);
    curl_free(raw);
    return value;
}

bool hasPart(
    CURLU* url,
    CURLUPart part
) {
    char* raw = nullptr;
    const CURLUcode result =
        curl_url_get(url, part, &raw, URL_GET_FLAGS);

    if (raw != nullptr) {
        curl_free(raw);
    }

    return result == CURLUE_OK;
}

bool setPart(
    CURLU* url,
    CURLUPart part,
    const std::string& value
) {
    return curl_url_set(
        url,
        part,
        value.c_str(),
        0
    ) == CURLUE_OK;
}

std::string percentEncode(std::string_view input) {
    constexpr char HEX[] = "0123456789ABCDEF";

    std::string result;
    result.reserve(input.size() * 3U);

    for (unsigned char value : input) {
        const bool unreserved =
            (value >= 'A' && value <= 'Z') ||
            (value >= 'a' && value <= 'z') ||
            (value >= '0' && value <= '9') ||
            value == '-' ||
            value == '.' ||
            value == '_' ||
            value == '~';

        if (unreserved) {
            result.push_back(static_cast<char>(value));
        }
        else {
            result.push_back('%');
            result.push_back(HEX[value >> 4]);
            result.push_back(HEX[value & 0x0F]);
        }
    }

    return result;
}

int hexValue(char value) {
    if (value >= '0' && value <= '9') {
        return value - '0';
    }

    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }

    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }

    return -1;
}

bool percentDecode(
    std::string_view input,
    std::string& output,
    bool plusAsSpace
) {
    output.clear();
    output.reserve(input.size());

    for (std::size_t i = 0; i < input.size(); ++i) {
        const char value = input[i];

        if (value == '%' ) {
            if (i + 2U >= input.size()) {
                return false;
            }

            const int high = hexValue(input[i + 1U]);
            const int low = hexValue(input[i + 2U]);

            if (high < 0 || low < 0) {
                return false;
            }

            output.push_back(
                static_cast<char>((high << 4) | low)
            );

            i += 2U;
        }
        else if (value == '+' && plusAsSpace) {
            output.push_back(' ');
        }
        else {
            output.push_back(value);
        }
    }

    return true;
}

std::string queryEncode(std::string_view input) {
    constexpr char HEX[] = "0123456789ABCDEF";

    std::string result;
    result.reserve(input.size() * 3U);

    for (unsigned char value : input) {
        if (value == ' ') {
            result.push_back('+');
            continue;
        }

        const bool unreserved =
            (value >= 'A' && value <= 'Z') ||
            (value >= 'a' && value <= 'z') ||
            (value >= '0' && value <= '9') ||
            value == '-' ||
            value == '.' ||
            value == '_' ||
            value == '~';

        if (unreserved) {
            result.push_back(static_cast<char>(value));
        }
        else {
            result.push_back('%');
            result.push_back(HEX[value >> 4]);
            result.push_back(HEX[value & 0x0F]);
        }
    }

    return result;
}

std::string queryDecode(std::string_view input) {
    std::string result;

    if (!percentDecode(input, result, true)) {
        return {};
    }

    return result;
}

struct QueryParameter {
    std::string name;
    std::string value;
};

std::vector<QueryParameter> parseQuery(
    const std::string& query
) {
    std::vector<QueryParameter> result;

    if (query.empty()) {
        return result;
    }

    std::size_t start = 0;

    while (start <= query.size()) {
        const std::size_t end = query.find('&', start);
        const std::size_t length =
            end == std::string::npos
                ? query.size() - start
                : end - start;

        const std::string_view item(
            query.data() + start,
            length
        );

        const std::size_t equals = item.find('=');

        const std::string_view rawName =
            equals == std::string_view::npos
                ? item
                : item.substr(0, equals);

        const std::string_view rawValue =
            equals == std::string_view::npos
                ? std::string_view{}
                : item.substr(equals + 1U);

        result.push_back({
            queryDecode(rawName),
            queryDecode(rawValue)
        });

        if (end == std::string::npos) {
            break;
        }

        start = end + 1U;
    }

    return result;
}

std::string buildQuery(
    const std::vector<QueryParameter>& parameters
) {
    std::string result;

    for (const auto& parameter : parameters) {
        if (!result.empty()) {
            result.push_back('&');
        }

        result += queryEncode(parameter.name);
        result.push_back('=');
        result += queryEncode(parameter.value);
    }

    return result;
}

bool validUrl(CURLU* url) {
    return
        hasPart(url, CURLUPART_SCHEME) &&
        hasPart(url, CURLUPART_HOST);
}

std::int64_t createHandle(CURLU* parsedUrl) {
    auto entry = std::make_shared<UrlEntry>();

    curl_url_cleanup(entry->url);
    entry->url = parsedUrl;

    std::lock_guard lock(handlesMutex);

    if (nextHandle <= 0 ||
        nextHandle == std::numeric_limits<std::int64_t>::max()) {
        throw std::runtime_error("URL handle limit exceeded");
    }

    const std::int64_t id = nextHandle++;
    handles.emplace(id, std::move(entry));

    return id;
}

CURLU* parseUrl(const std::string& value) {
    CURLU* url = curl_url();

    if (url == nullptr) {
        return nullptr;
    }

    const CURLUcode result = curl_url_set(
        url,
        CURLUPART_URL,
        value.c_str(),
        CURLU_NON_SUPPORT_SCHEME
    );

    if (result != CURLUE_OK || !validUrl(url)) {
        curl_url_cleanup(url);
        return nullptr;
    }

    return url;
}

std::string encodeArgument(
    const std::vector<RegisterValue>& arguments,
    const char* functionName,
    bool queryMode
) {
    checkArgumentCount(arguments, 1, functionName);

    const std::string& value =
        stringArgument(arguments, 0, functionName);

    return queryMode
        ? queryEncode(value)
        : percentEncode(value);
}

std::string decodeArgument(
    const std::vector<RegisterValue>& arguments,
    const char* functionName,
    bool queryMode
) {
    checkArgumentCount(arguments, 1, functionName);

    const std::string& value =
        stringArgument(arguments, 0, functionName);

    std::string result;

    if (!percentDecode(value, result, queryMode)) {
        return {};
    }

    return result;
}

}

void registerRuntimeURL(Runtime& runtime) {
    runtime.registerFunction(
        "urlParse",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "urlParse");

            CURLU* url = parseUrl(
                stringArgument(arguments, 0, "urlParse")
            );

            if (url == nullptr) {
                return KirSize{0};
            }

            return KirSize{createHandle(url)};
        }
    );

    runtime.registerFunction(
        "urlIsValid",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "urlIsValid");

            CURLU* url = parseUrl(
                stringArgument(arguments, 0, "urlIsValid")
            );

            if (url == nullptr) {
                return false;
            }

            curl_url_cleanup(url);
            return true;
        }
    );

    runtime.registerFunction(
        "urlClose",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "urlClose");

            const std::int64_t id =
                sizeArgument(arguments, 0, "urlClose");

            {
                std::lock_guard lock(handlesMutex);
                handles.erase(id);
            }

            return NullValue{};
        }
    );

    const auto registerGetter =
        [&runtime](
            const char* name,
            CURLUPart part
        ) {
            runtime.registerFunction(
                name,
                [name, part](
                    VM&,
                    const std::vector<RegisterValue>& arguments
                ) -> RegisterValue {
                    checkArgumentCount(arguments, 1, name);

                    return withUrl(
                        sizeArgument(arguments, 0, name),
                        [part](CURLU* url) -> RegisterValue {
                            return getPart(url, part);
                        }
                    );
                }
            );
        };

    registerGetter("urlScheme", CURLUPART_SCHEME);
    registerGetter("urlUsername", CURLUPART_USER);
    registerGetter("urlPassword", CURLUPART_PASSWORD);
    registerGetter("urlHost", CURLUPART_HOST);
    registerGetter("urlPath", CURLUPART_PATH);
    registerGetter("urlQuery", CURLUPART_QUERY);
    registerGetter("urlFragment", CURLUPART_FRAGMENT);

    runtime.registerFunction(
        "urlPort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "urlPort");

            return withUrl(
                sizeArgument(arguments, 0, "urlPort"),
                [](CURLU* url) -> RegisterValue {
                    const std::string value =
                        getPart(url, CURLUPART_PORT);

                    if (value.empty()) {
                        return std::int32_t{-1};
                    }

                    try {
                        const long port = std::stol(value);

                        if (port < 0 || port > 65535) {
                            return std::int32_t{-1};
                        }

                        return static_cast<std::int32_t>(port);
                    }
                    catch (...) {
                        return std::int32_t{-1};
                    }
                }
            );
        }
    );

    const auto registerHas =
        [&runtime](
            const char* name,
            CURLUPart part
        ) {
            runtime.registerFunction(
                name,
                [name, part](
                    VM&,
                    const std::vector<RegisterValue>& arguments
                ) -> RegisterValue {
                    checkArgumentCount(arguments, 1, name);

                    return withUrl(
                        sizeArgument(arguments, 0, name),
                        [part](CURLU* url) -> RegisterValue {
                            return hasPart(url, part);
                        }
                    );
                }
            );
        };

    registerHas("urlHasAuthority", CURLUPART_HOST);
    registerHas("urlHasUsername", CURLUPART_USER);
    registerHas("urlHasPassword", CURLUPART_PASSWORD);
    registerHas("urlHasPort", CURLUPART_PORT);
    registerHas("urlHasQuery", CURLUPART_QUERY);
    registerHas("urlHasFragment", CURLUPART_FRAGMENT);

    const auto registerSetter =
        [&runtime](
            const char* name,
            CURLUPart part
        ) {
            runtime.registerFunction(
                name,
                [name, part](
                    VM&,
                    const std::vector<RegisterValue>& arguments
                ) -> RegisterValue {
                    checkArgumentCount(arguments, 2, name);

                    const std::int64_t handle =
                        sizeArgument(arguments, 0, name);

                    const std::string& value =
                        stringArgument(arguments, 1, name);

                    return withUrl(
                        handle,
                        [part, &value](CURLU* url) -> RegisterValue {
                            return setPart(url, part, value);
                        }
                    );
                }
            );
        };

    registerSetter("urlSetScheme", CURLUPART_SCHEME);
    registerSetter("urlSetUsername", CURLUPART_USER);
    registerSetter("urlSetPassword", CURLUPART_PASSWORD);
    registerSetter("urlSetHost", CURLUPART_HOST);
    registerSetter("urlSetPath", CURLUPART_PATH);
    registerSetter("urlSetQuery", CURLUPART_QUERY);
    registerSetter("urlSetFragment", CURLUPART_FRAGMENT);

    runtime.registerFunction(
        "urlSetPort",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "urlSetPort");

            const std::int64_t handle =
                sizeArgument(arguments, 0, "urlSetPort");

            const std::int32_t port =
                intArgument(arguments, 1, "urlSetPort");

            if (port < 0 || port > 65535) {
                return false;
            }

            const std::string value = std::to_string(port);

            return withUrl(
                handle,
                [&value](CURLU* url) -> RegisterValue {
                    return curl_url_set(
                        url,
                        CURLUPART_PORT,
                        value.c_str(),
                        0
                    ) == CURLUE_OK;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlBuild",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "urlBuild");

            return withUrl(
                sizeArgument(arguments, 0, "urlBuild"),
                [](CURLU* url) -> RegisterValue {
                    char* raw = nullptr;

                    if (curl_url_get(
                        url,
                        CURLUPART_URL,
                        &raw,
                        0
                    ) != CURLUE_OK || raw == nullptr) {
                        return std::string{};
                    }

                    std::string result(raw);
                    curl_free(raw);
                    return result;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQueryCount",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "urlQueryCount");

            return withUrl(
                sizeArgument(arguments, 0, "urlQueryCount"),
                [](CURLU* url) -> RegisterValue {
                    const auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    return KirSize{
                        static_cast<std::int64_t>(parameters.size())
                    };
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQueryName",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "urlQueryName");

            const std::int64_t index =
                sizeArgument(arguments, 1, "urlQueryName");

            return withUrl(
                sizeArgument(arguments, 0, "urlQueryName"),
                [index](CURLU* url) -> RegisterValue {
                    const auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    if (index >= static_cast<std::int64_t>(parameters.size())) {
                        return std::string{};
                    }

                    return parameters[static_cast<std::size_t>(index)].name;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQueryValueAt",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "urlQueryValueAt");

            const std::int64_t index =
                sizeArgument(arguments, 1, "urlQueryValueAt");

            return withUrl(
                sizeArgument(arguments, 0, "urlQueryValueAt"),
                [index](CURLU* url) -> RegisterValue {
                    const auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    if (index >= static_cast<std::int64_t>(parameters.size())) {
                        return std::string{};
                    }

                    return parameters[static_cast<std::size_t>(index)].value;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQueryHas",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "urlQueryHas");

            const std::string& name =
                stringArgument(arguments, 1, "urlQueryHas");

            return withUrl(
                sizeArgument(arguments, 0, "urlQueryHas"),
                [&name](CURLU* url) -> RegisterValue {
                    const auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    for (const auto& parameter : parameters) {
                        if (parameter.name == name) {
                            return true;
                        }
                    }

                    return false;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQueryGet",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "urlQueryGet");

            const std::string& name =
                stringArgument(arguments, 1, "urlQueryGet");

            return withUrl(
                sizeArgument(arguments, 0, "urlQueryGet"),
                [&name](CURLU* url) -> RegisterValue {
                    const auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    for (const auto& parameter : parameters) {
                        if (parameter.name == name) {
                            return parameter.value;
                        }
                    }

                    return std::string{};
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQueryAdd",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 3, "urlQueryAdd");

            const std::string& name =
                stringArgument(arguments, 1, "urlQueryAdd");
            const std::string& value =
                stringArgument(arguments, 2, "urlQueryAdd");

            return withUrl(
                sizeArgument(arguments, 0, "urlQueryAdd"),
                [&name, &value](CURLU* url) -> RegisterValue {
                    auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    parameters.push_back({name, value});

                    const std::string query = buildQuery(parameters);

                    return curl_url_set(
                        url,
                        CURLUPART_QUERY,
                        query.c_str(),
                        0
                    ) == CURLUE_OK;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQuerySet",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 3, "urlQuerySet");

            const std::string& name =
                stringArgument(arguments, 1, "urlQuerySet");
            const std::string& value =
                stringArgument(arguments, 2, "urlQuerySet");

            return withUrl(
                sizeArgument(arguments, 0, "urlQuerySet"),
                [&name, &value](CURLU* url) -> RegisterValue {
                    auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    std::vector<QueryParameter> updated;
                    bool replaced = false;

                    for (const auto& parameter : parameters) {
                        if (parameter.name == name) {
                            if (!replaced) {
                                updated.push_back({name, value});
                                replaced = true;
                            }
                        }
                        else {
                            updated.push_back(parameter);
                        }
                    }

                    if (!replaced) {
                        updated.push_back({name, value});
                    }

                    const std::string query = buildQuery(updated);

                    return curl_url_set(
                        url,
                        CURLUPART_QUERY,
                        query.c_str(),
                        0
                    ) == CURLUE_OK;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlQueryRemove",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "urlQueryRemove");

            const std::string& name =
                stringArgument(arguments, 1, "urlQueryRemove");

            return withUrl(
                sizeArgument(arguments, 0, "urlQueryRemove"),
                [&name](CURLU* url) -> RegisterValue {
                    const auto parameters =
                        parseQuery(getPart(url, CURLUPART_QUERY));

                    std::vector<QueryParameter> updated;
                    bool removed = false;

                    for (const auto& parameter : parameters) {
                        if (parameter.name == name) {
                            removed = true;
                        }
                        else {
                            updated.push_back(parameter);
                        }
                    }

                    if (!removed) {
                        return false;
                    }

                    const std::string query = buildQuery(updated);

                    if (updated.empty()) {
                        return curl_url_set(
                            url,
                            CURLUPART_QUERY,
                            nullptr,
                            0
                        ) == CURLUE_OK;
                    }

                    return curl_url_set(
                        url,
                        CURLUPART_QUERY,
                        query.c_str(),
                        0
                    ) == CURLUE_OK;
                }
            );
        }
    );

    runtime.registerFunction(
        "urlEncode",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            return encodeArgument(arguments, "urlEncode", false);
        }
    );

    runtime.registerFunction(
        "urlDecode",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            return decodeArgument(arguments, "urlDecode", false);
        }
    );

    runtime.registerFunction(
        "urlEncodeQuery",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            return encodeArgument(arguments, "urlEncodeQuery", true);
        }
    );

    runtime.registerFunction(
        "urlDecodeQuery",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            return decodeArgument(arguments, "urlDecodeQuery", true);
        }
    );
}