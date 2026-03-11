#ifndef UTILS_SERIALIZATION_H
#define UTILS_SERIALIZATION_H

#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

template<typename T>
concept Numeric = std::is_arithmetic_v<T>;

template<typename T>
concept Container = requires(T a)
{
    a.begin();
    a.end();
    a.size();
};

class SerializedIStream {
    public:
        SerializedIStream(uint8_t* buffer, std::size_t area);
        std::size_t available() const;
        template<Numeric T>
        SerializedIStream& deserialize_numeric(T& x);
        template<Container T>
        SerializedIStream& deserialize_indexed(T& x, std::size_t amount);
    private:
        std::span<uint8_t> area_;
        std::size_t index_;
};

class SerializedOStream {
    public:
        SerializedOStream(uint8_t* buffer, std::size_t area);
        std::size_t available() const;
        template<Numeric T>
        SerializedOStream& serialize_numeric(T& x);
        template<Container T>
        SerializedOStream& serialize_indexed(T& x, std::size_t amount);
    private:
        std::span<uint8_t> area_;
        std::size_t index_;
};

#ifdef __LITTLE_ENDIAN__

template<Numeric T>
SerializedIStream& SerializedIStream::deserialize_numeric(T& x) {
    auto size = sizeof(T);
    ::memcpy(&x, area_.data()+index_, size);
    return *this;
}

template<Container T>
SerializedIStream& SerializedIStream::deserialize_indexed(T& x, std::size_t amount) {
    for(std::size_t i = 0; i < amount; ++i) {
        deserialize_numeric(x[i]);
    }
    return *this;
}

template<Numeric T>
SerializedOStream& SerializedOStream::serialize_numeric(T& x) {
    auto size = sizeof(T);
    ::memcpy(area_.data()+index_, &x, size);
    return *this;
}

template<Container T>
SerializedOStream& SerializedOStream::serialize_indexed(T& x, std::size_t amount) {
    uint16_t size = x.size();
    serialize_numeric(size);
    for(std::size_t i = 0; i < amount; ++i) {
        serialize_numeric(x[i]);
    }
    return *this;
}

#endif //__LITTLE_ENDIAN__

#endif //UTILS_SERIALIZATION_H