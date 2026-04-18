#include <gtest/gtest.h>
#include "common/utils/serialization.hpp"
#include <cstdint>
#include <string>
#include <vector>


// Test: single numeric serialize-deserialize round-trip
TEST(Serialization, SingleUint8RoundTrip) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t input = 42;
    out.serialize_numeric(input);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t output = 0;
    in.deserialize_numeric(output);
    EXPECT_EQ(output, 42);
}

TEST(Serialization, SingleUint64RoundTrip) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t input = 0xDEADBEEFCAFEBABE;
    out.serialize_numeric(input);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t output = 0;
    in.deserialize_numeric(output);
    EXPECT_EQ(output, input);
}


// Test: multiple consecutive numerics
TEST(Serialization, TwoConsecutiveUint64) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t a = 111, b = 222;
    out.serialize_numeric(a);
    out.serialize_numeric(b);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t ra = 0, rb = 0;
    in.deserialize_numeric(ra);
    in.deserialize_numeric(rb);
    EXPECT_EQ(ra, 111) << "First value should be 111";
    EXPECT_EQ(rb, 222) << "Second value corrupted — index_ not advancing?";
}

TEST(Serialization, ThreeConsecutiveMixedTypes) {
    std::vector<uint8_t> buf(64, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t  a = 0xAB;
    uint64_t b = 0x1234567890ABCDEF;
    uint16_t c = 0xFFEE;
    out.serialize_numeric(a);
    out.serialize_numeric(b);
    out.serialize_numeric(c);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint8_t  ra = 0;
    uint64_t rb = 0;
    uint16_t rc = 0;
    in.deserialize_numeric(ra);
    in.deserialize_numeric(rb);
    in.deserialize_numeric(rc);
    EXPECT_EQ(ra, a);
    EXPECT_EQ(rb, b) << "uint64 after uint8 corrupted — wrong offset";
    EXPECT_EQ(rc, c) << "uint16 after uint64 corrupted — wrong offset";
}


// Test: available() tracks remaining space correctly
TEST(Serialization, AvailableDecreasesOnWrite) {
    std::vector<uint8_t> buf(32, 0);
    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    EXPECT_EQ(out.available(), 32u);

    uint8_t x = 1;
    out.serialize_numeric(x);
    EXPECT_EQ(out.available(), 31u) << "available() should decrease by sizeof(uint8_t)";

    uint64_t y = 2;
    out.serialize_numeric(y);
    EXPECT_EQ(out.available(), 23u) << "available() should decrease by sizeof(uint64_t)";
}

TEST(Serialization, AvailableDecreasesOnRead) {
    std::vector<uint8_t> buf(32, 0);
    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    EXPECT_EQ(in.available(), 32u);

    uint8_t x;
    in.deserialize_numeric(x);
    EXPECT_EQ(in.available(), 31u) << "available() should decrease by sizeof(uint8_t)";

    uint64_t y;
    in.deserialize_numeric(y);
    EXPECT_EQ(in.available(), 23u) << "available() should decrease by sizeof(uint64_t)";
}


// Test: indexed (container) serialize/deserialize
TEST(Serialization, StringRoundTrip) {
    std::vector<uint8_t> buf(128, 0);
    std::string input = "Hello, world!";
    uint16_t len = input.size();

    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    out.serialize_numeric(len);
    out.serialize_indexed(input, len);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint16_t rlen = 0;
    in.deserialize_numeric(rlen);
    EXPECT_EQ(rlen, len);

    std::string output(rlen, '\0');
    in.deserialize_indexed(output, rlen);
    EXPECT_EQ(output, input);
}

TEST(Serialization, NumericThenStringThenNumeric) {
    std::vector<uint8_t> buf(256, 0);
    uint64_t a = 999;
    std::string s = "test_message";
    uint16_t slen = s.size();
    uint64_t b = 777;

    SerializedOStream out(std::span<uint8_t>(buf.data(), buf.size()));
    out.serialize_numeric(a);
    out.serialize_numeric(slen);
    out.serialize_indexed(s, slen);
    out.serialize_numeric(b);

    SerializedIStream in(std::span<uint8_t>(buf.data(), buf.size()));
    uint64_t ra = 0;
    in.deserialize_numeric(ra);
    uint16_t rslen = 0;
    in.deserialize_numeric(rslen);
    std::string rs(rslen, '\0');
    in.deserialize_indexed(rs, rslen);
    uint64_t rb = 0;
    in.deserialize_numeric(rb);

    EXPECT_EQ(ra, a);
    EXPECT_EQ(rs, s);
    EXPECT_EQ(rb, b) << "Value after string is corrupted — offsets broken";
}
