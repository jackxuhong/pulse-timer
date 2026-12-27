// Reads the hub's JSON replies, and quotes strings for what's sent to it. No Windows calls.
#pragma once
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

struct Json {
    enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
    std::string s;                  // Str: the text, UTF-8; Num and Bool: as written
    std::vector<Json> items;        // Arr, Obj
    std::vector<std::string> keys;  // Obj: items' keys, in the same order
    const Json& operator[](const char* key) const {  // a Null one if there's no such key
        static const Json none;
        for (size_t i = 0; i < keys.size(); i++) if (keys[i] == key) return items[i];
        return none;
    }
};

struct JsonReader {
    const std::string& t;
    size_t p = 0;
    void space() { while (p < t.size() && strchr(" \t\r\n", t[p]) && t[p]) p++; }
    bool take(char c) { space(); if (p >= t.size() || t[p] != c) return false; p++; return true; }
    bool hex4(unsigned* u) {
        if (p + 4 > t.size()) return false;
        *u = 0;
        for (int i = 0; i < 4; i++) {
            char c = t[p++];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            *u = *u * 16 + d;
        }
        return true;
    }
    static void utf8(std::string* o, unsigned u) {
        if (u < 0x80) *o += (char)u;
        else if (u < 0x800) { *o += (char)(0xC0 | u >> 6); *o += (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { *o += (char)(0xE0 | u >> 12); *o += (char)(0x80 | (u >> 6 & 63)); *o += (char)(0x80 | (u & 63)); }
        else { *o += (char)(0xF0 | u >> 18); *o += (char)(0x80 | (u >> 12 & 63)); *o += (char)(0x80 | (u >> 6 & 63)); *o += (char)(0x80 | (u & 63)); }
    }
    bool string(std::string* o) {
        if (!take('"')) return false;
        while (p < t.size()) {
            char c = t[p++];
            if (c == '"') return true;
            if (c != '\\') { *o += c; continue; }
            if (p >= t.size()) return false;
            c = t[p++];
            const char* esc = strchr("b\bf\fn\nr\rt\t\"\"\\\\//", c);
            if (c == 'u') {
                unsigned u, lo;
                if (!hex4(&u)) return false;
                if (u >= 0xD800 && u < 0xDC00) {  // half of a pair
                    if (t.compare(p, 2, "\\u") != 0) return false;
                    p += 2;
                    if (!hex4(&lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
                    u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                }
                utf8(o, u);
            } else if (c && esc) *o += esc[1];
            else return false;
        }
        return false;
    }
    bool value(Json* j, int depth) {
        space();
        if (p >= t.size() || depth > 32) return false;
        char c = t[p];
        if (c == '"') { j->type = Json::Str; return string(&j->s); }
        if (c == '{' || c == '[') {
            char end = c == '{' ? '}' : ']';
            j->type = c == '{' ? Json::Obj : Json::Arr;
            p++;
            if (take(end)) return true;
            do {
                if (c == '{') {
                    j->keys.emplace_back();
                    if (!string(&j->keys.back()) || !take(':')) return false;
                }
                j->items.emplace_back();
                if (!value(&j->items.back(), depth + 1)) return false;
            } while (take(','));
            return take(end);
        }
        size_t a = p;
        while (p < t.size() && (isalnum((unsigned char)t[p]) || strchr("+-.", t[p])) && t[p]) p++;
        j->s = t.substr(a, p - a);
        if (j->s == "null") { j->s.clear(); return true; }
        if (j->s == "true" || j->s == "false") { j->type = Json::Bool; return true; }
        char* rest;
        strtod(j->s.c_str(), &rest);
        j->type = Json::Num;
        return !j->s.empty() && !*rest;
    }
};
inline bool parseJson(const std::string& text, Json* out) {
    JsonReader r{ text };
    *out = Json();
    if (!r.value(out, 0)) return false;
    r.space();
    return r.p == text.size();
}

inline std::string jsonQuote(const std::string& s) {  // UTF-8 in, a JSON string out
    std::string o = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if ((unsigned char)c < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += c;
    }
    return o + "\"";
}
