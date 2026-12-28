#pragma once
#include <string>

std::string toUtf8(const std::wstring& s);
std::wstring fromUtf8(const std::string& s);
// One http or https request, waiting for the reply: its status, or 0 if there was none. `headers`: "Name: value\r\n"
// lines, or empty. Redirects are only followed when asked: a POST followed to another page would look like it worked.
int httpRequest(const wchar_t* method, const std::wstring& url, const std::wstring& headers, const std::string& body,
                bool followRedirects, std::string* reply);
