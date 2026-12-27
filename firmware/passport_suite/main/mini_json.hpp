#pragma once
// 极简 JSON 解析器（自包含，主机/固件通用）。
// 只实现本模块需要的：对象、数组、字符串、数字、bool、null；UTF-8 按字节透传。
// 目的：让钓鱼客户端逻辑能脱离 ESP-IDF / cJSON 在主机上编译测试；固件里也可直接用，
// 不增加外部依赖。内存用调用方传入的缓冲池，避免动态分配（嵌入式友好）。
//
// 用法：
//   char pool[8192];
//   JsonDoc doc(pool, sizeof(pool));
//   JVal root;
//   if (doc.parse(text, root)) {
//     const JVal* e = root.get("energy");
//     int n = e ? e->asInt() : 0;
//   }
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cctype>

namespace passport { namespace mjson {

enum class Type : uint8_t { Null, Bool, Num, Str, Obj, Arr };

struct JVal;
struct JPair { const char* key; JVal* val; };

struct JVal {
    Type type{Type::Null};
    bool b{};
    double num{};
    const char* str{};        // Str: 指向解析缓冲内的字符串
    JPair* members{}; uint16_t count{};   // Obj
    JVal** items{}; uint16_t nitems{};    // Arr

    const JVal* get(const char* key) const {
        if (type != Type::Obj || !members) return nullptr;
        for (uint16_t i = 0; i < count; ++i)
            if (members[i].key && !strcmp(members[i].key, key)) return members[i].val;
        return nullptr;
    }
    const JVal* at(uint16_t i) const {
        return (type == Type::Arr && items && i < nitems) ? items[i] : nullptr;
    }
    int asInt() const { return type == Type::Num ? (int)num : 0; }
    double asDouble() const { return type == Type::Num ? num : 0.0; }
    bool asBool() const { return type == Type::Bool ? b : false; }
    const char* asStr() const { return type == Type::Str ? str : ""; }
    bool isNull() const { return type == Type::Null; }
};

class JsonDoc {
public:
    JsonDoc(char* pool, size_t cap) : pool_(pool), cap_(cap) {}
    bool parse(const char* text, JVal& out) {
        pos_ = text; used_ = 0; depth_ = 0;
        skipWs();
        if (!parseValue(out)) return false;
        skipWs();
        return *pos_ == 0;   // 允许尾部空白已跳过
    }
private:
    const char* pos_{};
    char* pool_{}; size_t cap_{}, used_{};
    uint8_t depth_{};
    static constexpr uint8_t kMaxDepth = 24;

    void skipWs() { while (*pos_ && (unsigned char)*pos_ <= ' ') ++pos_; }
    char* alloc(size_t n) {
        if (used_ + n > cap_) return nullptr;
        char* p = pool_ + used_; used_ += n; return p;
    }
    bool parseValue(JVal& v) {
        skipWs();
        if (depth_ > kMaxDepth) return false;
        char c = *pos_;
        if (c == '{') return parseObj(v);
        if (c == '[') return parseArr(v);
        if (c == '"') { v.type = Type::Str; return parseString(v.str); }
        if (c == 't') { v.type = Type::Bool; v.b = true; return consume("true"); }
        if (c == 'f') { v.type = Type::Bool; v.b = false; return consume("false"); }
        if (c == 'n') { v.type = Type::Null; return consume("null"); }
        if (c == '-' || std::isdigit((unsigned char)c)) return parseNum(v);
        return false;
    }
    bool consume(const char* lit) {
        size_t n = strlen(lit);
        if (strncmp(pos_, lit, n)) return false;
        pos_ += n; return true;
    }
    bool parseString(const char*& out) {
        char* bufOut = nullptr;
        if (!parseStringInto(bufOut)) return false;
        out = bufOut; return true;
    }
    bool parseStringInto(char*& out) {
        if (*pos_ != '"') return false;
        ++pos_;
        // 先量出这个字符串解码后的实际长度再申请。此前按「剩余全部长度」申请，
        // 每个字符串都吃掉几乎整个 pool，字段一多（如 sea/nearest 的 56 个字符串）
        // 16KB 池瞬间耗尽导致误报「数据解析失败」——其实 JSON 本身完全合法。
        const char* scan = pos_;
        size_t need = 0;
        while (*scan && *scan != '"') {
            if (*scan == '\\' && scan[1]) {
                ++scan;
                if (*scan == 'u') { scan += 1; for (int k = 0; k < 4 && *scan; ++k) ++scan; need += 1; }
                else { ++need; ++scan; }
            } else { ++need; ++scan; }
        }
        char* buf = alloc(need + 1);
        if (!buf) return false;
        size_t n = 0;
        while (*pos_ && *pos_ != '"') {
            if (*pos_ == '\\') {
                ++pos_;
                char e = *pos_++;
                switch (e) {
                    case 'n': buf[n++] = '\n'; break;
                    case 'r': buf[n++] = '\r'; break;
                    case 't': buf[n++] = '\t'; break;
                    case 'b': buf[n++] = '\b'; break;
                    case 'f': buf[n++] = '\f'; break;
                    case '"': buf[n++] = '"';  break;
                    case '\\':buf[n++] = '\\'; break;
                    case '/': buf[n++] = '/';  break;
                    case 'u': {  // \uXXXX -> 只保留 ASCII；非 ASCII 取低字节近似（够显示分类用）
                        unsigned cp = 0;
                        for (int k = 0; k < 4 && *pos_; ++k, ++pos_)
                            cp = cp * 16 + (isxdigit((unsigned char)*pos_) ?
                                 (isdigit((unsigned char)*pos_) ? *pos_ - '0' : (tolower(*pos_) - 'a' + 10)) : 0);
                        buf[n++] = (char)(cp & 0xFF);
                        break;
                    }
                    default: buf[n++] = e;
                }
            } else {
                buf[n++] = *pos_++;   // UTF-8 字节透传
            }
        }
        if (*pos_ != '"') return false;
        ++pos_; buf[n] = 0; out = buf; return true;
    }
    bool parseNum(JVal& v) {
        const char* start = pos_;
        if (*pos_ == '-') ++pos_;
        while (std::isdigit((unsigned char)*pos_)) ++pos_;
        if (*pos_ == '.') { ++pos_; while (std::isdigit((unsigned char)*pos_)) ++pos_; }
        if (*pos_ == 'e' || *pos_ == 'E') {
            ++pos_; if (*pos_ == '+' || *pos_ == '-') ++pos_;
            while (std::isdigit((unsigned char)*pos_)) ++pos_;
        }
        if (pos_ == start) return false;
        char* tmp = alloc(pos_ - start + 1);
        if (!tmp) return false;
        memcpy(tmp, start, pos_ - start); tmp[pos_ - start] = 0;
        v.type = Type::Num; v.num = strtod(tmp, nullptr); return true;
    }
    bool parseObj(JVal& v) {
        v.type = Type::Obj; v.members = nullptr; v.count = 0;
        ++pos_; skipWs();
        if (*pos_ == '}') { ++pos_; return true; }
        ++depth_;
        while (*pos_) {
            skipWs();
            char* key = nullptr;
            if (!parseStringInto(key)) { --depth_; return false; }
            skipWs();
            if (*pos_ != ':') { --depth_; return false; }
            ++pos_; skipWs();
            JVal* val = (JVal*)alloc(sizeof(JVal));
            if (!val) { --depth_; return false; }
            *val = JVal{};
            if (!parseValue(*val)) { --depth_; return false; }
            JPair* arr = (JPair*)alloc((v.count + 1) * sizeof(JPair));
            if (!arr) { --depth_; return false; }
            for (uint16_t i = 0; i < v.count; ++i) arr[i] = v.members[i];
            arr[v.count].key = key; arr[v.count].val = val;
            v.members = arr; ++v.count;
            skipWs();
            if (*pos_ == ',') { ++pos_; continue; }
            if (*pos_ == '}') { ++pos_; --depth_; return true; }
            --depth_; return false;
        }
        --depth_; return false;
    }
    bool parseArr(JVal& v) {
        v.type = Type::Arr; v.items = nullptr; v.nitems = 0;
        ++pos_; skipWs();
        if (*pos_ == ']') { ++pos_; return true; }
        ++depth_;
        while (*pos_) {
            skipWs();
            JVal* val = (JVal*)alloc(sizeof(JVal));
            if (!val) { --depth_; return false; }
            *val = JVal{};
            if (!parseValue(*val)) { --depth_; return false; }
            JVal** arr = (JVal**)alloc((v.nitems + 1) * sizeof(JVal*));
            if (!arr) { --depth_; return false; }
            for (uint16_t i = 0; i < v.nitems; ++i) arr[i] = v.items[i];
            arr[v.nitems] = val; v.items = arr; ++v.nitems;
            skipWs();
            if (*pos_ == ',') { ++pos_; continue; }
            if (*pos_ == ']') { ++pos_; --depth_; return true; }
            --depth_; return false;
        }
        --depth_; return false;
    }
};

}} // namespace passport::mjson
