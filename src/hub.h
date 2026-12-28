// Pulse Hub: its people, and finished workouts as pulse.workout/1 records. The formats are in the pulse-home repo:
// architecture/api.md, workout-record.md and device-integration.md. What's waiting to be sent is in the history itself
// (Entry::hub); main.cpp decides when to ask and keeps the files, so the thread here only talks to the hub.
#pragma once
#include <windows.h>
#include <map>
#include <string>
#include <vector>
#include "exercises.h"
#include "store.h"

struct HubPerson {
    std::wstring id, name;                       // id: digits
    std::map<std::wstring, std::wstring> names;  // by the hub's language code: en, zh
};
// The reply to GET /profiles. False if it isn't one, so another server at that address is never taken for the hub.
bool parseHubPeople(const std::string& body, std::vector<HubPerson>* out);
Names hubNames(const HubPerson& p, const std::vector<std::wstring>& langs);  // their name for each of the app's languages

struct HubExercise { std::wstring id, name; int part = P_OTHER; bool weighted = false; };
// The reply to GET /exercises, without the cardio ones: Strength logs sets. False if it isn't one.
bool parseHubExercises(const std::string& body, std::vector<HubExercise>* out);
// Brings `v` in line with the hub's exercises. One that's here already, by link or else by name (`builtinNames` as for
// linkLifts), is linked and stays as it is; the rest are added at the end. One the hub no longer has is unlinked, and
// hidden if it came from there, until it's back. Nothing is taken out or moved, so history keeps its exercises. True if `v` changed.
bool mergeHubExercises(std::vector<Exercise>& v, const std::vector<HubExercise>& hub, const std::map<std::wstring, std::wstring>& builtinNames);

// An address as typed, tidied: "hub:8080/" -> "http://hub:8080". Empty if it can't be one.
std::wstring hubAddress(const std::wstring& typed);

struct HubRecord {
    std::wstring personId, personName, device, version;
    std::wstring program;    // a timer's name, as shown
    bool lb = false;         // weights go in this unit, as they're shown
    long long deviceTime = 0;  // wall-clock ms at sending: the hub corrects a tablet clock that's off by it
    std::map<std::wstring, std::wstring> english;  // lang\en.txt, for the built-in exercises' names
    std::map<std::wstring, std::wstring> exercises;  // an exercise's id here -> its id on the hub, for those linked
};
std::string hubRecord(const Entry& e, const HubRecord& r);

struct HubReply {
    int gen = 0;            // hubAsk's
    int status = 0;         // 0: no reply
    std::string body;
    std::wstring path;      // hubAsk's
    std::wstring profile;   // whose workout was sent, and which
    long long when = 0;
};
// Asks on a thread, then posts `msg` to `hwnd` with a HubReply* in lParam, for the window to delete. Gets `path`
// (/profiles, /exercises), or posts `record` to it (/workouts) as `profile`'s workout `when`.
void hubAsk(HWND hwnd, UINT msg, int gen, const std::wstring& address, const std::wstring& path, const std::string& record = "",
            const std::wstring& profile = L"", long long when = 0);
