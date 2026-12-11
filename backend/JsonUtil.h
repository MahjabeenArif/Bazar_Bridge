#ifndef BAZAARBRIDGE_JSON_UTIL_H
#define BAZAARBRIDGE_JSON_UTIL_H

#include "../dsa/HashTable.h"
#include <cctype>
#include <iomanip>
#include <sstream>
#include <string>

namespace bb {
namespace backend {

inline std::string jsonEscape(const std::string& s) {
    std::ostringstream oss;
    for (std::size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        switch (c) {
            case '"': oss << "\\\""; break;
            case '\\': oss << "\\\\"; break;
            case '\b': oss << "\\b"; break;
            case '\f': oss << "\\f"; break;
            case '\n': oss << "\\n"; break;
            case '\r': oss << "\\r"; break;
            case '\t': oss << "\\t"; break;
            default:
                if (c < 0x20) {
                    oss << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec;
                } else {
                    oss << static_cast<char>(c);
                }
        }
    }
    return oss.str();
}

inline std::string jsonStr(const std::string& s) {
    return "\"" + jsonEscape(s) + "\"";
}

inline std::string jsonNum(double val) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << val;
    return oss.str();
}

/**
 * Parses a flat JSON object body {"key":"value","num":12,"flag":true} into a custom HashTable.
 */
inline void parseFlatJsonObject(const std::string& body, dsa::HashTable<std::string>& out) {
    std::size_t i = 0;
    const std::size_t n = body.size();

    auto skipWs = [&]() {
        while (i < n && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    };

    auto readQuoted = [&]() -> std::string {
        std::string res;
        if (i >= n || body[i] != '"') return res;
        ++i;
        while (i < n) {
            char c = body[i++];
            if (c == '"') break;
            if (c == '\\' && i < n) {
                char e = body[i++];
                switch (e) {
                    case '"': res += '"'; break;
                    case '\\': res += '\\'; break;
                    case '/': res += '/'; break;
                    case 'n': res += '\n'; break;
                    case 'r': res += '\r'; break;
                    case 't': res += '\t'; break;
                    default: res += e; break;
                }
            } else {
                res += c;
            }
        }
        return res;
    };

    skipWs();
    if (i >= n || body[i] != '{') return;
    ++i;

    while (i < n) {
        skipWs();
        if (i < n && body[i] == '}') break;
        if (i < n && body[i] == ',') { ++i; continue; }
        if (i >= n || body[i] != '"') break;

        std::string key = readQuoted();
        skipWs();
        if (i >= n || body[i] != ':') break;
        ++i;
        skipWs();

        std::string val;
        if (i < n && body[i] == '"') {
            val = readQuoted();
        } else if (i < n && (body[i] == '{' || body[i] == '[')) {
            char openC = body[i];
            char closeC = (openC == '{') ? '}' : ']';
            int depth = 0;
            std::size_t start = i;
            bool inStr = false;
            while (i < n) {
                char c = body[i++];
                if (c == '"' && (i < 2 || body[i - 2] != '\\')) inStr = !inStr;
                if (!inStr) {
                    if (c == openC) ++depth;
                    else if (c == closeC) {
                        --depth;
                        if (depth == 0) break;
                    }
                }
            }
            val = body.substr(start, i - start);
        } else {
            std::size_t start = i;
            while (i < n && body[i] != ',' && body[i] != '}' && !std::isspace(static_cast<unsigned char>(body[i]))) {
                ++i;
            }
            val = body.substr(start, i - start);
            if (val == "null") val = "";
        }
        out.put(key, val);
    }
}

inline std::string getJsonField(const dsa::HashTable<std::string>& map,
                                const std::string& key,
                                const std::string& fallback = "") {
    std::string* ptr = map.find(key);
    return ptr ? *ptr : fallback;
}

} // namespace backend
} // namespace bb

#endif // BAZAARBRIDGE_JSON_UTIL_H
