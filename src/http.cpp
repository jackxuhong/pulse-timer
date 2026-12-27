#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include "http.h"
#pragma comment(lib, "winhttp.lib")

using std::string;
using std::wstring;

string toUtf8(const wstring& w) {
    string s(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], (int)s.size(), nullptr, nullptr);
    return s;
}
wstring fromUtf8(const string& s) {
    wstring w(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], (int)w.size());
    return w;
}

int httpRequest(const wchar_t* method, const wstring& url, const wstring& headers, const string& body, bool followRedirects, string* reply) {
    wchar_t host[256], path[4096];
    URL_COMPONENTS u = { sizeof u };
    u.lpszHostName = host;
    u.dwHostNameLength = 256;
    u.lpszUrlPath = path;  // with the query string, since lpszExtraInfo isn't asked for
    u.dwUrlPathLength = 4096;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return 0;
    bool ok = false;
    HINTERNET s = WinHttpOpen(L"PulseTimer", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = nullptr, r = nullptr;
    if (s) {
        DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;  // GitHub needs TLS 1.2; ask for it rather than rely on 8.1's defaults
        WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls);
        WinHttpSetTimeouts(s, 10000, 10000, 15000, 30000);
        c = WinHttpConnect(s, host, u.nPort, 0);
    }
    if (c) r = WinHttpOpenRequest(c, method, path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (r && !followRedirects) {
        DWORD off = WINHTTP_DISABLE_REDIRECTS;
        if (!WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off)) { WinHttpCloseHandle(r); r = nullptr; }
    }
    DWORD status = 0, len = sizeof status;
    if (r && WinHttpSendRequest(r, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(), headers.empty() ? 0 : (DWORD)-1L,
                                body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) &&
        WinHttpReceiveResponse(r, nullptr) &&
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX)) {
        reply->clear();
        char buf[16384];
        DWORD n;
        while ((ok = WinHttpReadData(r, buf, sizeof buf, &n) != FALSE) && n && reply->size() < 50000000) reply->append(buf, n);
        ok = ok && reply->size() < 50000000;
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok ? (int)status : 0;
}
