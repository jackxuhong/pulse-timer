// Auto-update over HTTPS from the repo's GitHub Releases (see update.h).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <atomic>
#include <mutex>
#include <thread>
#include "http.h"
#include "update.h"
#include "version.h"
#pragma comment(lib, "bcrypt.lib")

using std::string;
using std::wstring;

static const wchar_t* kLatest = L"https://api.github.com/repos/jackxuhong/pulse-timer/releases/latest";
static std::atomic<Update> g_state{ Update::None };
static std::mutex g_m;  // guards g_rel and g_err
static Release g_rel;
static wstring g_err;

// GETs an https URL into *body; true on 200. GitHub redirects a download link to its file server.
static bool get(const wstring& url, const wchar_t* headers, string* body) {
    return url.compare(0, 8, L"https://") == 0 && httpRequest(L"GET", url, headers, "", true, body) == 200;
}

static string sha256(const string& d) {
    string hex;
    BCRYPT_ALG_HANDLE a;
    BCRYPT_HASH_HANDLE h;
    UCHAR out[32];
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return hex;
    if (BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        if (BCryptHashData(h, (PUCHAR)d.data(), (ULONG)d.size(), 0) == 0 && BCryptFinishHash(h, out, sizeof out, 0) == 0)
            for (UCHAR b : out) { char x[3]; sprintf(x, "%02x", b); hex += x; }
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(a, 0);
    return hex;
}

// Runs a command line and waits for it; true if it exits with 0.
static bool run(wstring cmd, DWORD flags, bool wait) {
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, flags, nullptr, nullptr, &si, &pi)) return false;
    DWORD code = 0;
    if (wait) { WaitForSingleObject(pi.hProcess, 120000); GetExitCodeProcess(pi.hProcess, &code); }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

bool updateCheck(const wstring& exeDir, bool quiet) {
    if (GetFileAttributesW((exeDir + L"\\uninstall.cmd").c_str()) == INVALID_FILE_ATTRIBUTES) return false;  // a development copy
    Update s = g_state;
    if (s == Update::Checking || s == Update::Downloading || s == Update::Installing) return true;
    g_state = Update::Checking;
    std::thread([quiet] {
        string j;
        Release r;
        if (!get(kLatest, L"Accept: application/vnd.github+json\r\n", &j) || !parseRelease(j, &r)) { g_state = quiet ? Update::None : Update::CheckFailed; return; }
        if (versionNumber(r.version) <= versionNumber(APP_VERSION)) { g_state = quiet ? Update::None : Update::UpToDate; return; }
        { std::lock_guard<std::mutex> l(g_m); g_rel = r; }
        g_state = Update::Available;
    }).detach();
    return true;
}

Update updateState() { return g_state; }
wstring updateVersion() { std::lock_guard<std::mutex> l(g_m); return fromUtf8(g_rel.version); }
wstring updateError() { std::lock_guard<std::mutex> l(g_m); return g_err; }

void updateInstall() {
    Update was = g_state;
    if (was != Update::Available && was != Update::Failed) return;
    g_state = Update::Downloading;
    std::thread([] {
        Release r;
        { std::lock_guard<std::mutex> l(g_m); r = g_rel; }
        auto fail = [](const wchar_t* why) { std::lock_guard<std::mutex> l(g_m); g_err = why; g_state = Update::Failed; };
        string zip;
        if (!get(fromUtf8(r.url), L"", &zip)) return fail(L"update.err.download");
        if (sha256(zip) != r.sha256) return fail(L"update.err.damaged");
        wchar_t tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        wstring dir = wstring(tmp) + L"PulseTimer-update", zipPath = dir + L".zip";
        HANDLE f = CreateFileW(zipPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD n = 0;
        bool wrote = f != INVALID_HANDLE_VALUE && WriteFile(f, zip.data(), (DWORD)zip.size(), &n, nullptr) && n == zip.size();
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        if (!wrote) return fail(L"update.err.save");
        // Paths go through the environment so quotes in them can't break the command. The tablet's PowerShell 4 has no
        // Expand-Archive, but Windows 8.1's .NET 4.5 can unzip.
        SetEnvironmentVariableW(L"PT_ZIP", zipPath.c_str());
        SetEnvironmentVariableW(L"PT_DIR", dir.c_str());
        if (!run(L"powershell -NoProfile -Command \"Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $env:PT_DIR; "
                 L"Add-Type -AssemblyName System.IO.Compression.FileSystem; [IO.Compression.ZipFile]::ExtractToDirectory($env:PT_ZIP, $env:PT_DIR)\"",
                 CREATE_NO_WINDOW, true))
            return fail(L"update.err.unzip");
        // install.cmd /update waits for this app to quit, then copies the files and starts the new version.
        if (!run(L"cmd /c \"\"" + dir + L"\\install.cmd\" /update\"", CREATE_NEW_CONSOLE, false))
            return fail(L"update.err.start");
        g_state = Update::Installing;
    }).detach();
}
