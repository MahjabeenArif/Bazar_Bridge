#ifndef BAZAARBRIDGE_SECURITY_UTIL_H
#define BAZAARBRIDGE_SECURITY_UTIL_H

#include "../dsa/DynamicArray.h"
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>

namespace bb {
namespace backend {

inline std::string hashSecret(const std::string& raw, const std::string& salt = "BB_CS214_2026") {
    std::string combined = salt + ":" + raw;
    unsigned long long h1 = 14695981039346656037ULL;
    unsigned long long h2 = 5381ULL;
    for (std::size_t i = 0; i < combined.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(combined[i]);
        h1 ^= c;
        h1 *= 1099511628211ULL;
        h2 = ((h2 << 5) + h2) + c;
    }
    std::ostringstream oss;
    oss << std::hex << h1 << "_" << h2;
    return oss.str();
}

inline std::string nowTimestamp() {
    std::time_t now = std::time(nullptr);
    std::tm* lt = std::localtime(&now);
    if (!lt) return "2026-12-01 12:00:00";
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", lt);
    return std::string(buf);
}

inline std::string escapeField(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        char c = in[i];
        if (c == '\\') out += "\\\\";
        else if (c == '|') out += "\\p";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "";
        else if (c == ';') out += "\\s";
        else out += c;
    }
    return out;
}

inline std::string unescapeField(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '\\' && i + 1 < in.size()) {
            char nxt = in[i + 1];
            if (nxt == '\\') { out += '\\'; ++i; }
            else if (nxt == 'p') { out += '|'; ++i; }
            else if (nxt == 'n') { out += '\n'; ++i; }
            else if (nxt == 's') { out += ';'; ++i; }
            else { out += in[i]; }
        } else {
            out += in[i];
        }
    }
    return out;
}

inline dsa::DynamicArray<std::string> splitPipeFields(const std::string& line) {
    dsa::DynamicArray<std::string> parts;
    std::string curr;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '|') {
            parts.pushBack(unescapeField(curr));
            curr.clear();
        } else {
            curr += line[i];
        }
    }
    parts.pushBack(unescapeField(curr));
    return parts;
}

inline dsa::DynamicArray<std::string> splitCharRaw(const std::string& s, char delim) {
    dsa::DynamicArray<std::string> parts;
    std::string curr;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == delim) {
            parts.pushBack(curr);
            curr.clear();
        } else {
            curr += s[i];
        }
    }
    parts.pushBack(curr);
    return parts;
}

inline std::string trimWhitespace(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

} // namespace backend
} // namespace bb

#endif // BAZAARBRIDGE_SECURITY_UTIL_H
