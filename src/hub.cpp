#define WIN32_LEAN_AND_MEAN
#include "hub.h"
#include <algorithm>
#include <memory>
#include <thread>
#include "http.h"
#include "json.h"
#pragma comment(lib, "user32.lib")

using std::string;
using std::wstring;

static wstring oneLine(const string& utf8) {  // fit for a line of a text file
    wstring s = fromUtf8(utf8).substr(0, 80);
    for (auto& c : s) if (c < 32) c = L' ';
    s.erase(0, s.find_first_not_of(L' '));
    s.erase(s.find_last_not_of(L' ') + 1);
    return s;
}
bool parseHubPeople(const string& body, std::vector<HubPerson>* out) {
    Json j;
    out->clear();
    if (!parseJson(body, &j) || j["profiles"].type != Json::Arr) return false;
    for (auto& p : j["profiles"].items) {
        HubPerson h;
        const string& id = p["id"].s;
        if (id.empty() || id.size() > 15 || id.find_first_not_of("0123456789") != string::npos) continue;
        h.id = fromUtf8(id);
        h.name = oneLine(p["name"].s);
        const Json& n = p["names"];
        for (size_t i = 0; i < n.keys.size(); i++) {
            wstring v = oneLine(n.items[i].s);
            if (n.items[i].type == Json::Str && !v.empty()) h.names[fromUtf8(n.keys[i])] = v;
        }
        if (!h.name.empty()) out->push_back(h);
    }
    return true;
}
Names hubNames(const HubPerson& p, const std::vector<wstring>& langs) {
    Names n;
    for (auto& l : langs) {
        auto it = p.names.find(l.substr(0, l.find(L'-')));  // "zh-Hans" here is "zh" on the hub
        n[l] = it == p.names.end() ? p.name : it->second;
    }
    return n;
}

wstring hubAddress(const wstring& typed) {
    wstring s = typed;
    while (!s.empty() && (s.back() == L' ' || s.back() == L'/')) s.pop_back();
    s.erase(0, s.find_first_not_of(L' '));
    if (s.empty()) return s;
    if (s.find(L"://") == wstring::npos) s = L"http://" + s;
    size_t host = lower(s).compare(0, 7, L"http://") == 0 ? 7 : lower(s).compare(0, 8, L"https://") == 0 ? 8 : 0;
    if (!host || s.size() <= host || s.back() == L':' || s[host] == L':' || s[host] == L'/') return L"";
    for (wchar_t c : s) if (c <= 32 || c == L'?' || c == L'#' || c == L'@' || c == L'\\') return L"";
    return s;
}

// The names the hub's starter library uses where they differ from ours, so those sets land on the hub's exercise.
static const struct { const wchar_t *id, *hub; } kHubName[] = {
    { L"squat", L"Back squat" }, { L"dips", L"Dip" }, { L"barbell_row", L"Bent-over row" }, { L"curl", L"Dumbbell curl" },
    { L"lateral_raise", L"Dumbbell lateral raise" },
};
static wstring exerciseName(const Lift& l, const std::map<wstring, wstring>& english) {
    for (auto& k : kHubName) if (l.id == k.id) return k.hub;
    auto it = english.find(L"ex." + l.id);
    return it != english.end() ? it->second : l.name.empty() ? L"Exercise" : l.name;
}

static string q(const wstring& s) { return jsonQuote(toUtf8(s)); }
static string kv(const char* k, const string& v) { return ",\"" + string(k) + "\":" + v; }  // a field after the first
static string kv(const char* k, long long v) { return kv(k, std::to_string(v)); }
static string timerBlock(const Entry& e) {
    const Plan& p = e.plan;
    bool rounds = p.mode == Mode::Emom || p.mode == Mode::Tabata || p.mode == Mode::Custom;
    string s = "{\"mode\":" + q(modeId(p.mode)) + kv("warmup_s", p.warmup);
    if (p.mode != Mode::Stopwatch && p.mode != Mode::Custom) s += kv("work_s", p.work);
    if (p.mode == Mode::Tabata) s += kv("rest_s", p.rest);
    if (rounds) s += kv("rounds", p.rounds);
    if (p.mode == Mode::Custom) {
        s += kv("sets", p.sets) + kv("set_rest_s", p.setRest) + ",\"steps\":[";
        for (size_t i = 0; i < p.custom.size(); i++)
            s += string(i ? "," : "") + "{\"kind\":" + (p.custom[i].kind == Kind::Rest ? "\"rest\"" : "\"work\"") + kv("s", p.custom[i].secs) +
                 (p.custom[i].name.empty() ? "" : kv("name", q(p.custom[i].name))) + "}";
        s += "]";
    }
    if (rounds || p.mode == Mode::Amrap) s += kv("rounds_done", e.rounds);
    if (!e.laps.empty()) {
        s += ",\"laps_ms\":[";
        for (size_t i = 0; i < e.laps.size(); i++) s += (i ? "," : "") + std::to_string(e.laps[i]);
        s += "]";
    }
    return s + "}";
}
static string strengthBlock(const Entry& e, const HubRecord& r) {
    string s = "{\"sets\":[";
    bool first = true;
    for (auto& g : e.log) {
        const Lift& l = e.lifts[g.lift];
        s += string(first ? "" : ",") + "{\"exercise\":" + q(exerciseName(l, r.english));
        first = false;
        if (l.kind != ExKind::Hold) s += kv("reps", g.reps);
        if (g.secs) s += kv("duration_s", g.secs);
        if (g.kg > 0) {
            char b[32];
            snprintf(b, sizeof b, "%g", shownWeight(g.kg, r.lb));
            s += kv("weight", string(b)) + kv("unit", r.lb ? "\"lb\"" : "\"kg\"");
        }
        if (l.rest) s += kv("rest_s", l.rest);
        s += "}";
    }
    return s + "]}";
}
string hubRecord(const Entry& e, const HubRecord& r) {
    const long long k1970 = 11644473600000LL;  // the app's times count from 1601, as Windows does
    long long start = e.when - k1970;
    wstring id = L"timer-" + r.device + L"-" + std::to_wstring(start);
    if (!e.secs) id += L"-p" + r.personId;  // version 1's logs start on the minute, so two people's can be the same
    string s = "{\"format\":\"pulse.workout/1\"" + kv("id", q(id)) +
               kv("app", "\"pulse-timer\"") + kv("app_version", q(r.version)) + kv("device", q(r.device)) +
               ",\"person\":{\"id\":" + q(r.personId) + kv("name", q(r.personName)) + "}" + kv("units", r.lb ? "\"imperial\"" : "\"metric\"") +
               kv("started_at_ms", start) + kv("device_time_ms", r.deviceTime - k1970) + kv("duration_s", std::min(e.secs, 7 * 86400)) +
               kv("ended", e.finished ? "\"complete\"" : "\"early\"");
    if (e.strength) s += kv("activity", "\"strength\"") + kv("kind", "\"strength\"") + kv("strength", strengthBlock(e, r));
    else s += kv("activity", "\"timer\"") + kv("kind", "\"other\"") + ",\"program\":{\"kind\":" + q(modeId(e.plan.mode)) + kv("name", q(r.program)) + "}" +
              kv("timer", timerBlock(e));
    return s + "}";
}

void hubAsk(HWND hwnd, UINT msg, int gen, const wstring& address, const string& record, const wstring& profile, long long when) {
    std::thread([=] {
        auto r = std::make_unique<HubReply>();
        r->gen = gen;
        r->profile = profile;
        r->when = when;
        r->status = record.empty() ? httpRequest(L"GET", address + L"/api/v1/profiles", L"", "", false, &r->body)
                                   : httpRequest(L"POST", address + L"/api/v1/workouts", L"Content-Type: application/json\r\n", record, false, &r->body);
        if (PostMessageW(hwnd, msg, 0, (LPARAM)r.get())) r.release();
    }).detach();
}
