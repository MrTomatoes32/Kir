#include "runtime.hpp"
#include "path.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;

struct HttpRequest {
    std::string method;
    std::string url;
    std::string body;
    std::string userAgent = "Kir/0.1.0";

    std::vector<std::string> headers;
    std::vector<std::string> cookies;

    long timeout = 30000;
    bool followRedirects = true;

    std::atomic_bool cancelled{false};
};

struct HttpResponse {
    long status = 0;

    std::string body;
    std::string statusText;
    std::string error;

    std::unordered_map<std::string, std::string> headers;
    std::vector<std::string> cookies;

    std::int64_t contentLength = -1;
};

std::mutex stateMutex;

std::unordered_map<std::int64_t, std::shared_ptr<HttpRequest>> requests;
std::unordered_map<std::int64_t, std::shared_ptr<HttpResponse>> responses;

std::int64_t nextHandle = 1;

std::once_flag curlInitFlag;
CURLcode curlInitResult = CURLE_FAILED_INIT;

void initializeCurl() {
    std::call_once(curlInitFlag, [] {
        curlInitResult = curl_global_init(CURL_GLOBAL_DEFAULT);
    });

    if (curlInitResult != CURLE_OK) {
        throw std::runtime_error("Cannot initialize libcurl");
    }
}

void checkArguments(
    const std::vector<RegisterValue>& arguments,
    std::size_t count,
    const char* name
) {
    if (arguments.size() != count) {
        throw std::runtime_error(
            std::string(name) + " expects " +
            std::to_string(count) + " argument(s)"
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

bool boolArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* name
) {
    const auto* value =
        std::get_if<bool>(&arguments.at(index));

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(name) + " expects a bool argument"
        );
    }

    return *value;
}

std::int64_t createHandle() {
    std::lock_guard lock(stateMutex);

    if (nextHandle == std::numeric_limits<std::int64_t>::max()) {
        throw std::runtime_error("HTTP handle limit reached");
    }

    return nextHandle++;
}

std::shared_ptr<HttpRequest> getRequest(
    std::int64_t handle,
    const char* name
) {
    std::lock_guard lock(stateMutex);

    const auto it = requests.find(handle);

    if (it == requests.end()) {
        throw std::runtime_error(
            std::string(name) + ": invalid or expired request handle"
        );
    }

    return it->second;
}

std::shared_ptr<HttpResponse> getResponse(
    std::int64_t handle,
    const char* name
) {
    std::lock_guard lock(stateMutex);

    const auto it = responses.find(handle);

    if (it == responses.end()) {
        throw std::runtime_error(
            std::string(name) + ": invalid or closed response handle"
        );
    }

    return it->second;
}

std::string lower(std::string value) {
    std::transform(
        value.begin(),
        value.end(),
        value.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return value;
}

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");

    if (first == std::string::npos) {
        return {};
    }

    const auto last = value.find_last_not_of(" \t\r\n");

    return value.substr(0, last - first + 1);
}

size_t writeBody(
    char* data,
    size_t size,
    size_t count,
    void* userdata
) {
    if (size != 0 &&
        count > std::numeric_limits<size_t>::max() / size) {
        return 0;
    }

    const size_t bytes = size * count;

    auto* response =
        static_cast<HttpResponse*>(userdata);

    response->body.append(data, bytes);

    return bytes;
}

size_t writeHeader(
    char* data,
    size_t size,
    size_t count,
    void* userdata
) {
    if (size != 0 &&
        count > std::numeric_limits<size_t>::max() / size) {
        return 0;
    }

    const size_t bytes = size * count;

    auto* response =
        static_cast<HttpResponse*>(userdata);

    std::string line(data, bytes);

    if (line.rfind("HTTP/", 0) == 0) {
        response->headers.clear();
        response->cookies.clear();

        const auto firstSpace = line.find(' ');
        const auto secondSpace = line.find(' ', firstSpace + 1);

        if (firstSpace != std::string::npos) {
            if (secondSpace != std::string::npos) {
                response->statusText =
                    trim(line.substr(secondSpace + 1));
            }
            else {
                response->statusText.clear();
            }
        }

        return bytes;
    }

    const auto separator = line.find(':');

    if (separator == std::string::npos) {
        return bytes;
    }

    const std::string name =
        trim(line.substr(0, separator));

    const std::string value =
        trim(line.substr(separator + 1));

    const std::string key = lower(name);

    auto& stored = response->headers[key];

    if (!stored.empty()) {
        stored += ", ";
    }

    stored += value;

    if (key == "set-cookie") {
        response->cookies.push_back(value);
    }

    return bytes;
}

int progressCallback(
    void* userdata,
    curl_off_t,
    curl_off_t,
    curl_off_t,
    curl_off_t
) {
    auto* request =
        static_cast<HttpRequest*>(userdata);

    return request->cancelled.load()
        ? 1
        : 0;
}

struct CurlHeaders {
    curl_slist* value = nullptr;

    ~CurlHeaders() {
        if (value != nullptr) {
            curl_slist_free_all(value);
        }
    }

    void append(const std::string& header) {
        curl_slist* updated =
            curl_slist_append(value, header.c_str());

        if (updated == nullptr) {
            throw std::runtime_error(
                "Cannot allocate HTTP header list"
            );
        }

        value = updated;
    }
};

struct CurlMime {
    curl_mime* value = nullptr;

    ~CurlMime() {
        if (value != nullptr) {
            curl_mime_free(value);
        }
    }
};

FILE* openUtf8FileForWriting(
    const std::string& path
) {
    const fs::path filePath =
        KirPath::fromUtf8(path);

#ifdef _WIN32
    return _wfopen(
        filePath.c_str(),
        L"wb"
    );
#else
    return std::fopen(
        filePath.c_str(),
        "wb"
    );
#endif
}

bool executeRequest(
    const std::shared_ptr<HttpRequest>& request,
    HttpResponse& response,
    FILE* output = nullptr
) {
    initializeCurl();

    CURL* curl = curl_easy_init();

    if (curl == nullptr) {
        response.error = "Cannot create CURL handle";
        return false;
    }

    char errorBuffer[CURL_ERROR_SIZE]{};

    CurlHeaders headers;

    try {
        for (const auto& header : request->headers) {
            headers.append(header);
        }

        for (const auto& cookie : request->cookies) {
            headers.append("Cookie: " + cookie);
        }
    }
    catch (const std::exception& error) {
        response.error = error.what();
        curl_easy_cleanup(curl);
        return false;
    }

    curl_easy_setopt(curl, CURLOPT_URL, request->url.c_str());
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request->method.c_str());

    curl_easy_setopt(curl, CURLOPT_USERAGENT, request->userAgent.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, request->followRedirects ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, request->timeout);

    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, output != nullptr
        ? nullptr
        : writeBody
    );

    if (output != nullptr) {
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, output);
    }
    else {
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    }

    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, writeHeader);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response);

    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progressCallback);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, request.get());
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);

    if (headers.value != nullptr) {
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers.value);
    }

    if (!request->body.empty()) {
        curl_easy_setopt(
            curl,
            CURLOPT_POSTFIELDS,
            request->body.data()
        );

        curl_easy_setopt(
            curl,
            CURLOPT_POSTFIELDSIZE_LARGE,
            static_cast<curl_off_t>(request->body.size())
        );
    }

    const CURLcode result =
        curl_easy_perform(curl);

    curl_easy_getinfo(
        curl,
        CURLINFO_RESPONSE_CODE,
        &response.status
    );

    curl_off_t contentLength = -1;

    if (
        curl_easy_getinfo(
            curl,
            CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,
            &contentLength
        ) == CURLE_OK &&
        contentLength >= 0 &&
        contentLength <= std::numeric_limits<std::int64_t>::max()
    ) {
        response.contentLength =
            static_cast<std::int64_t>(contentLength);
    }

    char* effectiveUrl = nullptr;

    if (
        curl_easy_getinfo(
            curl,
            CURLINFO_EFFECTIVE_URL,
            &effectiveUrl
        ) == CURLE_OK &&
        effectiveUrl != nullptr
    ) {
        (void)effectiveUrl;
    }

    if (result != CURLE_OK) {
        response.error = errorBuffer[0] != '\0'
            ? errorBuffer
            : curl_easy_strerror(result);
    }

    curl_easy_cleanup(curl);

    return result == CURLE_OK;
}

std::int64_t storeResponse(
    std::shared_ptr<HttpResponse> response
) {
    const std::int64_t handle = createHandle();

    std::lock_guard lock(stateMutex);
    responses.emplace(handle, std::move(response));

    return handle;
}

std::int64_t sendRequest(std::int64_t handle) {
    auto request = getRequest(handle, "httpSend");

    auto response =
        std::make_shared<HttpResponse>();

    if (request->cancelled.load()) {
        response->error = "Request was cancelled";
    }
    else {
        executeRequest(request, *response);
    }

    {
        std::lock_guard lock(stateMutex);
        requests.erase(handle);
    }

    return storeResponse(std::move(response));
}

std::int64_t createRequest(
    const std::string& method,
    const std::string& url
) {
    if (method.empty() || url.empty()) {
        throw std::runtime_error(
            "HTTP method and URL cannot be empty"
        );
    }

    auto request = std::make_shared<HttpRequest>();

    request->method = method;
    request->url = url;

    const std::int64_t handle = createHandle();

    {
        std::lock_guard lock(stateMutex);
        requests.emplace(handle, std::move(request));
    }

    return handle;
}

std::int64_t simpleRequest(
    const std::string& method,
    const std::string& url,
    const std::string& body = {}
) {
    const std::int64_t handle =
        createRequest(method, url);

    auto request = getRequest(handle, "HTTP request");
    request->body = body;

    return sendRequest(handle);
}

std::string headerValue(
    const HttpResponse& response,
    const std::string& name
) {
    const auto it =
        response.headers.find(lower(name));

    return it == response.headers.end()
        ? std::string{}
        : it->second;
}

std::string joinCookies(const HttpResponse& response) {
    std::string result;

    for (const auto& cookie : response.cookies) {
        if (!result.empty()) {
            result += "\n";
        }

        result += cookie;
    }

    return result;
}

bool downloadFile(
    const std::string& url,
    const std::string& path
) {
    if (url.empty() || path.empty()) {
        return false;
    }

    FILE* output =
        openUtf8FileForWriting(path);

    if (output == nullptr) {
        return false;
    }

    auto request = std::make_shared<HttpRequest>();

    request->method = "GET";
    request->url = url;

    HttpResponse response;

    const bool success =
        executeRequest(request, response, output);

    const bool closed =
        std::fclose(output) == 0;

    return success &&
           closed &&
           response.status >= 200 &&
           response.status < 300;
}

struct UploadFileData {
    std::ifstream stream;
};

size_t readUploadFile(
    char* buffer,
    size_t size,
    size_t count,
    void* userdata
) {
    auto* file =
        static_cast<UploadFileData*>(userdata);

    if (
        size != 0 &&
        count > std::numeric_limits<size_t>::max() / size
    ) {
        return CURL_READFUNC_ABORT;
    }

    const size_t capacity = size * count;

    if (capacity == 0) {
        return 0;
    }

    const size_t maxRead = static_cast<size_t>(
        std::numeric_limits<std::streamsize>::max()
    );

    const size_t readCapacity =
        std::min(capacity, maxRead);

    file->stream.read(
        buffer,
        static_cast<std::streamsize>(readCapacity)
    );

    const std::streamsize bytes =
        file->stream.gcount();

    if (file->stream.bad()) {
        return CURL_READFUNC_ABORT;
    }

    return static_cast<size_t>(bytes);
}

int seekUploadFile(
    void* userdata,
    curl_off_t offset,
    int origin
) {
    auto* file =
        static_cast<UploadFileData*>(userdata);

    if (
        offset <
            static_cast<curl_off_t>(
                std::numeric_limits<std::streamoff>::min()
            ) ||
        offset >
            static_cast<curl_off_t>(
                std::numeric_limits<std::streamoff>::max()
            )
    ) {
        return CURL_SEEKFUNC_CANTSEEK;
    }

    std::ios_base::seekdir direction;

    switch (origin) {
        case SEEK_SET:
            direction = std::ios::beg;
            break;

        case SEEK_CUR:
            direction = std::ios::cur;
            break;

        case SEEK_END:
            direction = std::ios::end;
            break;

        default:
            return CURL_SEEKFUNC_CANTSEEK;
    }

    file->stream.clear();

    file->stream.seekg(
        static_cast<std::streamoff>(offset),
        direction
    );

    return file->stream
        ? CURL_SEEKFUNC_OK
        : CURL_SEEKFUNC_FAIL;
}

void freeUploadFile(void* userdata) {
    delete static_cast<UploadFileData*>(userdata);
}

bool uploadFile(
    const std::string& url,
    const std::string& path
) {
    if (url.empty() || path.empty()) {
        return false;
    }

    initializeCurl();

    const fs::path filePath =
        KirPath::fromUtf8(path);

    std::error_code fileSizeError;

    const std::uintmax_t fileSize =
        fs::file_size(filePath, fileSizeError);

    if (
        fileSizeError ||
        fileSize >
            static_cast<std::uintmax_t>(
                std::numeric_limits<curl_off_t>::max()
            )
    ) {
        return false;
    }

    auto file =
        std::make_unique<UploadFileData>();

    file->stream.open(
        filePath,
        std::ios::binary
    );

    if (!file->stream) {
        return false;
    }

    CURL* curl = curl_easy_init();

    if (curl == nullptr) {
        return false;
    }

    CurlMime mime;

    mime.value = curl_mime_init(curl);

    if (mime.value == nullptr) {
        curl_easy_cleanup(curl);
        return false;
    }

    curl_mimepart* part =
        curl_mime_addpart(mime.value);

    if (part == nullptr) {
        curl_easy_cleanup(curl);
        return false;
    }

    const std::string filename =
        KirPath::toUtf8(filePath.filename());

    if (
        curl_mime_name(part, "file") != CURLE_OK ||
        curl_mime_filename(
            part,
            filename.c_str()
        ) != CURLE_OK
    ) {
        curl_easy_cleanup(curl);
        return false;
    }

    const CURLcode mimeResult =
        curl_mime_data_cb(
            part,
            static_cast<curl_off_t>(fileSize),
            readUploadFile,
            seekUploadFile,
            freeUploadFile,
            file.get()
        );

    if (mimeResult != CURLE_OK) {
        curl_easy_cleanup(curl);
        return false;
    }

    file.release();

    long status = 0;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime.value);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 30000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    const CURLcode result =
        curl_easy_perform(curl);

    curl_easy_getinfo(
        curl,
        CURLINFO_RESPONSE_CODE,
        &status
    );

    curl_easy_cleanup(curl);

    return result == CURLE_OK &&
           status >= 200 &&
           status < 300;
}

} // namespace

void registerRuntimeHttp(Runtime& runtime) {
    runtime.registerFunction("httpGet",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGet");
            return KirSize{simpleRequest("GET", stringArgument(a, 0, "httpGet"))};
        });

    runtime.registerFunction("httpPost",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpPost");
            return KirSize{simpleRequest(
                "POST",
                stringArgument(a, 0, "httpPost"),
                stringArgument(a, 1, "httpPost")
            )};
        });

    runtime.registerFunction("httpPut",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpPut");
            return KirSize{simpleRequest(
                "PUT",
                stringArgument(a, 0, "httpPut"),
                stringArgument(a, 1, "httpPut")
            )};
        });

    runtime.registerFunction("httpPatch",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpPatch");
            return KirSize{simpleRequest(
                "PATCH",
                stringArgument(a, 0, "httpPatch"),
                stringArgument(a, 1, "httpPatch")
            )};
        });

    runtime.registerFunction("httpDelete",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpDelete");
            return KirSize{simpleRequest("DELETE", stringArgument(a, 0, "httpDelete"))};
        });

    runtime.registerFunction("httpHead",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpHead");
            return KirSize{simpleRequest("HEAD", stringArgument(a, 0, "httpHead"))};
        });

    runtime.registerFunction("httpOptions",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpOptions");
            return KirSize{simpleRequest("OPTIONS", stringArgument(a, 0, "httpOptions"))};
        });

    runtime.registerFunction("httpRequest",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpRequest");
            return KirSize{simpleRequest(
                stringArgument(a, 0, "httpRequest"),
                stringArgument(a, 1, "httpRequest")
            )};
        });

    runtime.registerFunction("httpCreateRequest",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpCreateRequest");
            return KirSize{createRequest(
                stringArgument(a, 0, "httpCreateRequest"),
                stringArgument(a, 1, "httpCreateRequest")
            )};
        });

    runtime.registerFunction("httpSetHeader",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 3, "httpSetHeader");

            auto request = getRequest(
                sizeArgument(a, 0, "httpSetHeader"),
                "httpSetHeader"
            );

            request->headers.push_back(
                stringArgument(a, 1, "httpSetHeader") +
                ": " +
                stringArgument(a, 2, "httpSetHeader")
            );

            return true;
        });

    runtime.registerFunction("httpSetBody",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpSetBody");

            getRequest(
                sizeArgument(a, 0, "httpSetBody"),
                "httpSetBody"
            )->body = stringArgument(a, 1, "httpSetBody");

            return true;
        });

    runtime.registerFunction("httpSetTimeout",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpSetTimeout");

            const auto timeout =
                longArgument(a, 1, "httpSetTimeout");

            if (timeout <= 0) {
                return false;
            }

            getRequest(
                sizeArgument(a, 0, "httpSetTimeout"),
                "httpSetTimeout"
            )->timeout = timeout;

            return true;
        });

    runtime.registerFunction("httpSetUserAgent",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpSetUserAgent");

            getRequest(
                sizeArgument(a, 0, "httpSetUserAgent"),
                "httpSetUserAgent"
            )->userAgent = stringArgument(a, 1, "httpSetUserAgent");

            return true;
        });

    runtime.registerFunction("httpSetFollowRedirects",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpSetFollowRedirects");

            getRequest(
                sizeArgument(a, 0, "httpSetFollowRedirects"),
                "httpSetFollowRedirects"
            )->followRedirects = boolArgument(a, 1, "httpSetFollowRedirects");

            return true;
        });

    runtime.registerFunction("httpSetCookie",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 3, "httpSetCookie");

            auto request = getRequest(
                sizeArgument(a, 0, "httpSetCookie"),
                "httpSetCookie"
            );

            request->cookies.push_back(
                stringArgument(a, 1, "httpSetCookie") +
                "=" +
                stringArgument(a, 2, "httpSetCookie")
            );

            return true;
        });

    runtime.registerFunction("httpSend",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpSend");
            return KirSize{
                sendRequest(sizeArgument(a, 0, "httpSend"))
            };
        });

    runtime.registerFunction("httpStatus",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpStatus");
            return static_cast<std::int32_t>(
                getResponse(sizeArgument(a, 0, "httpStatus"), "httpStatus")->status
            );
        });

    runtime.registerFunction("httpBody",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpBody");
            return getResponse(sizeArgument(a, 0, "httpBody"), "httpBody")->body;
        });

    runtime.registerFunction("httpGetBytes",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetBytes");
            return getResponse(sizeArgument(a, 0, "httpGetBytes"), "httpGetBytes")->body;
        });

    runtime.registerFunction("httpGetText",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetText");
            return getResponse(sizeArgument(a, 0, "httpGetText"), "httpGetText")->body;
        });

    runtime.registerFunction("httpGetJson",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetJson");
            return getResponse(sizeArgument(a, 0, "httpGetJson"), "httpGetJson")->body;
        });

    runtime.registerFunction("httpHeaders",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpHeaders");

            const auto response =
                getResponse(sizeArgument(a, 0, "httpHeaders"), "httpHeaders");

            std::string result;

            for (const auto& [name, value] : response->headers) {
                result += name + ": " + value + "\r\n";
            }

            return result;
        });

    runtime.registerFunction("httpHeader",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpHeader");

            return headerValue(
                *getResponse(sizeArgument(a, 0, "httpHeader"), "httpHeader"),
                stringArgument(a, 1, "httpHeader")
            );
        });

    runtime.registerFunction("httpIsSuccess",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpIsSuccess");
            const long status =
                getResponse(sizeArgument(a, 0, "httpIsSuccess"), "httpIsSuccess")->status;

            return status >= 200 && status < 300;
        });

    runtime.registerFunction("httpIsRedirect",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpIsRedirect");
            const long status =
                getResponse(sizeArgument(a, 0, "httpIsRedirect"), "httpIsRedirect")->status;

            return status >= 300 && status < 400;
        });

    runtime.registerFunction("httpIsError",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpIsError");
            const long status =
                getResponse(sizeArgument(a, 0, "httpIsError"), "httpIsError")->status;

            return status >= 400 || status == 0;
        });

    runtime.registerFunction("httpGetCookies",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetCookies");
            return joinCookies(
                *getResponse(sizeArgument(a, 0, "httpGetCookies"), "httpGetCookies")
            );
        });

    runtime.registerFunction("httpGetContentType",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetContentType");
            return headerValue(
                *getResponse(sizeArgument(a, 0, "httpGetContentType"), "httpGetContentType"),
                "content-type"
            );
        });

    runtime.registerFunction("httpGetContentLength",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetContentLength");
            return getResponse(
                sizeArgument(a, 0, "httpGetContentLength"),
                "httpGetContentLength"
            )->contentLength;
        });

    runtime.registerFunction("httpGetLocation",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetLocation");
            return headerValue(
                *getResponse(sizeArgument(a, 0, "httpGetLocation"), "httpGetLocation"),
                "location"
            );
        });

    runtime.registerFunction("httpClose",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpClose");

            const auto handle =
                sizeArgument(a, 0, "httpClose");

            std::lock_guard lock(stateMutex);

            if (responses.erase(handle) == 0) {
                throw std::runtime_error("httpClose: invalid response handle");
            }

            return NullValue{};
        });

    runtime.registerFunction("httpGetStatusText",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetStatusText");
            return getResponse(
                sizeArgument(a, 0, "httpGetStatusText"),
                "httpGetStatusText"
            )->statusText;
        });

    runtime.registerFunction("httpHasHeader",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpHasHeader");

            const auto response =
                getResponse(sizeArgument(a, 0, "httpHasHeader"), "httpHasHeader");

            return response->headers.find(
                lower(stringArgument(a, 1, "httpHasHeader"))
            ) != response->headers.end();
        });

    runtime.registerFunction("httpRemoveHeader",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpRemoveHeader");

            auto request = getRequest(
                sizeArgument(a, 0, "httpRemoveHeader"),
                "httpRemoveHeader"
            );

            const std::string target =
                lower(stringArgument(a, 1, "httpRemoveHeader"));

            const auto oldSize = request->headers.size();

            request->headers.erase(
                std::remove_if(
                    request->headers.begin(),
                    request->headers.end(),
                    [&](const std::string& header) {
                        const auto separator = header.find(':');

                        return separator != std::string::npos &&
                            lower(trim(header.substr(0, separator))) == target;
                    }
                ),
                request->headers.end()
            );

            return request->headers.size() != oldSize;
        });

    runtime.registerFunction("httpSetHeaders",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpSetHeaders");

            auto request = getRequest(
                sizeArgument(a, 0, "httpSetHeaders"),
                "httpSetHeaders"
            );

            const std::string& input =
                stringArgument(a, 1, "httpSetHeaders");

            std::vector<std::string> parsed;

            std::size_t start = 0;

            while (start < input.size()) {
                const auto end = input.find('\n', start);

                std::string line = trim(
                    input.substr(
                        start,
                        end == std::string::npos
                            ? std::string::npos
                            : end - start
                    )
                );

                if (!line.empty()) {
                    const auto separator = line.find(':');

                    if (
                        separator == std::string::npos ||
                        separator == 0
                    ) {
                        return false;
                    }

                    parsed.push_back(line);
                }

                if (end == std::string::npos) {
                    break;
                }

                start = end + 1;
            }

            request->headers = std::move(parsed);

            return true;
        });

    runtime.registerFunction("httpSetCookies",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpSetCookies");

            auto request = getRequest(
                sizeArgument(a, 0, "httpSetCookies"),
                "httpSetCookies"
            );

            const std::string& input =
                stringArgument(a, 1, "httpSetCookies");

            std::vector<std::string> parsed;

            std::size_t start = 0;

            while (start < input.size()) {
                const auto end = input.find(';', start);

                std::string cookie = trim(
                    input.substr(
                        start,
                        end == std::string::npos
                            ? std::string::npos
                            : end - start
                    )
                );

                if (!cookie.empty()) {
                    if (cookie.find('=') == std::string::npos) {
                        return false;
                    }

                    parsed.push_back(cookie);
                }

                if (end == std::string::npos) {
                    break;
                }

                start = end + 1;
            }

            request->cookies = std::move(parsed);

            return true;
        });

    runtime.registerFunction("httpGetRedirectUrl",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetRedirectUrl");

            return headerValue(
                *getResponse(
                    sizeArgument(a, 0, "httpGetRedirectUrl"),
                    "httpGetRedirectUrl"
                ),
                "location"
            );
        });

    runtime.registerFunction("httpGetError",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpGetError");
            return getResponse(
                sizeArgument(a, 0, "httpGetError"),
                "httpGetError"
            )->error;
        });

    runtime.registerFunction("httpDownload",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpDownload");

            return downloadFile(
                stringArgument(a, 0, "httpDownload"),
                stringArgument(a, 1, "httpDownload")
            );
        });

    runtime.registerFunction("httpUpload",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 2, "httpUpload");

            return uploadFile(
                stringArgument(a, 0, "httpUpload"),
                stringArgument(a, 1, "httpUpload")
            );
        });

    runtime.registerFunction("httpCancel",
        [](VM&, const auto& a) -> RegisterValue {
            checkArguments(a, 1, "httpCancel");

            auto request = getRequest(
                sizeArgument(a, 0, "httpCancel"),
                "httpCancel"
            );

            request->cancelled.store(true);

            return true;
        });
}