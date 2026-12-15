#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct Preferences {
    std::map<std::string, std::vector<uint8_t>> data;
    std::map<std::string, unsigned> writes;
    std::string fail;
    bool begin(const char*, bool) { return true; }
    void end() {}
    bool clear() { data.clear(); return true; }
    bool remove(const char* key) { return data.erase(key) != 0; }
    bool isKey(const char* key) { return data.count(key); }
    size_t putBytes(const char* key, const void* src, size_t n) {
        ++writes[key];
        if (key == fail) return 0;
        auto p = static_cast<const uint8_t*>(src);
        data[key].assign(p, p + n);
        return n;
    }
    size_t getBytes(const char* key, void* dst, size_t n) {
        if (!isKey(key) || data[key].size() > n) return 0;
        const auto& bytes = data[key];
        memcpy(dst, bytes.data(), bytes.size());
        return bytes.size();
    }
    uint32_t getUInt(const char* key, uint32_t v) { getBytes(key, &v, sizeof(v)); return v; }
    uint8_t getUChar(const char* key, uint8_t v) { getBytes(key, &v, sizeof(v)); return v; }
    bool getBool(const char* key, bool v) { return getUChar(key, v); }
    size_t putUInt(const char* key, uint32_t v) { return putBytes(key, &v, sizeof(v)); }
    size_t putUChar(const char* key, uint8_t v) { return putBytes(key, &v, sizeof(v)); }
    size_t putBool(const char* key, bool v) { return putUChar(key, v); }
};
