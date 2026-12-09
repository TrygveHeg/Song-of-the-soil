// Song Of The Soil - binær lagring (M7): enkel skriver/leser, små-endian, med lengdesjekk.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace sots {

class ByteWriter {
public:
    void u8(uint8_t v) { out_.push_back(v); }
    void u32(uint32_t v) { raw(&v, 4); }
    void i32(int32_t v) { raw(&v, 4); }
    void i64(int64_t v) { raw(&v, 8); }
    void u64(uint64_t v) { raw(&v, 8); }
    void f32(float v) { raw(&v, 4); }
    void str(const std::string& s) {
        u64(s.size());
        raw(s.data(), s.size());
    }
    template <class T>
    void pod_vec(const std::vector<T>& v) {
        static_assert(std::is_trivially_copyable<T>::value, "pod_vec: bare enkle typer");
        u64(v.size());
        raw(v.data(), v.size() * sizeof(T));
    }
    void raw(const void* p, size_t n) {
        const uint8_t* b = static_cast<const uint8_t*>(p);
        out_.insert(out_.end(), b, b + n);
    }
    std::vector<uint8_t> take() { return std::move(out_); }

private:
    std::vector<uint8_t> out_;
};

// Leser: for kort data eller urimelige lengder gir ok() == false og nullverdier, aldri lesing utenfor
class ByteReader {
public:
    ByteReader(const uint8_t* p, size_t n) : p_(p), n_(n) {}
    bool ok() const { return ok_; }
    size_t left() const { return n_ - i_; }
    uint8_t u8() { uint8_t v = 0; raw(&v, 1); return v; }
    uint32_t u32() { uint32_t v = 0; raw(&v, 4); return v; }
    int32_t i32() { int32_t v = 0; raw(&v, 4); return v; }
    int64_t i64() { int64_t v = 0; raw(&v, 8); return v; }
    uint64_t u64() { uint64_t v = 0; raw(&v, 8); return v; }
    float f32() { float v = 0; raw(&v, 4); return v; }
    std::string str() {
        uint64_t n = u64();
        if (!ok_ || n > left()) { ok_ = false; return {}; }
        std::string s(reinterpret_cast<const char*>(p_ + i_), n);
        i_ += n;
        return s;
    }
    template <class T>
    std::vector<T> pod_vec() {
        uint64_t n = u64();
        if (!ok_ || n > left() / sizeof(T)) { ok_ = false; return {}; }
        std::vector<T> v(n);
        raw(v.data(), n * sizeof(T));
        return v;
    }
    void raw(void* dst, size_t n) {
        if (!ok_ || n > left()) { ok_ = false; return; }
        std::memcpy(dst, p_ + i_, n);
        i_ += n;
    }
    void fail() { ok_ = false; }

private:
    const uint8_t* p_;
    size_t n_, i_ = 0;
    bool ok_ = true;
};

}  // namespace sots
