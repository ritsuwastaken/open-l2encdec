#include "rsa.h"
#include <algorithm>
#include <cstdint>
#include <gtest/gtest.h>
#include <l2encdec.h>
#include <string>
#include <vector>

TEST(RSABasic, AddRemovePaddingRoundTrip)
{
    std::string plain = "hello RSA test";
    std::vector<uint8_t> input(plain.begin(), plain.end());
    std::vector<uint8_t> padded;
    std::vector<uint8_t> out;

    size_t padded_size = rsa::add_padding(padded, input);
    ASSERT_GT(padded_size, 0u);
    ASSERT_EQ(padded.size() % 128, 0u);

    size_t out_size = rsa::remove_padding(out, padded);
    EXPECT_EQ(out_size, input.size());
    std::string result(out.begin(), out.end());
    EXPECT_EQ(result, plain);
}

TEST(RSABasic, RemovePaddingReadsPayloadAfterSize)
{
    std::vector<uint8_t> block(128, 0);
    block[3] = 5;
    std::copy_n(std::vector<uint8_t>{1, 2, 3, 4, 5}.begin(), 5, block.begin() + 4);
    std::vector<uint8_t> out;
    EXPECT_EQ(rsa::remove_padding(out, block), 5u);
    EXPECT_EQ(out, (std::vector<uint8_t>{1, 2, 3, 4, 5}));
}

TEST(RSAEncryptDecrypt, EncryptDecryptRoundTrip)
{
    const l2encdec::Params params = {
        .rsa_modulus = "75b4d6de5c016544068a1acf125869f43d2e09fc55b8b1e289556daf9b8757635593446288b3653da1ce91c87bb1a5c18f16323495c55d7d72c0890a83f69bfd1fd9434eb1c02f3e4679edfa43309319070129c267c85604d87bb65bae205de3707af1d2108881abb567c3b3d069ae67c3a4c6a3aa93d26413d4c66094ae2039",
        .rsa_public_exponent = "30b4c2d798d47086145c75063c8e841e719776e400291d7838d3e6c4405b504c6a07f8fca27f32b86643d2649d1d5f124cdd0bf272f0909dd7352fe10a77b34d831043d9ae541f8263c6fe3d1c14c2f04e43a7253a6dda9a8c1562cbd493c1b631a1957618ad5dfe5ca28553f746e2fc6f2db816c7db223ec91e955081c1de65",
        .rsa_private_exponent = "1d",
    };
    std::vector<unsigned char> input = {'D', 'A', 'T', 'A', '1', '2', '3', '4'};
    std::vector<unsigned char> enc, dec;
    ASSERT_EQ(rsa::encrypt(input, enc, params.rsa_modulus, params.rsa_public_exponent), 0);
    ASSERT_EQ(rsa::decrypt(enc, dec, params.rsa_modulus, params.rsa_private_exponent), 0);
    EXPECT_EQ(dec, input);
}

TEST(RSAEncryptDecrypt, PadsSmallResultsToFullBlock)
{
    std::vector<unsigned char> encrypted;
    ASSERT_EQ(rsa::encrypt(std::vector<unsigned char>{'A'}, encrypted, "101", "1"), 0);
    std::vector<unsigned char> expected(128, 0);
    expected.back() = 193;
    EXPECT_EQ(encrypted, expected);

    ASSERT_EQ(rsa::encrypt(std::vector<unsigned char>{'A'}, encrypted, "1", "1"), 0);
    EXPECT_EQ(encrypted, std::vector<unsigned char>(128, 0));
}

TEST(RSAEncryptDecrypt, RejectsInvalidKeys)
{
    const struct
    {
        std::string modulus;
        std::string exponent;
    } cases[] = {{"not hex", "1"}, {"101", "1\n"}, {"101", "-1"}, {"0", "1"}, {"100", "1"}, {"-101", "1"}, {"", "1"}};
    for (const auto &c : cases)
    {
        SCOPED_TRACE(c.modulus + "/" + c.exponent);
        std::vector<unsigned char> output;
        EXPECT_NE(rsa::encrypt(std::vector<unsigned char>{'A'}, output, c.modulus, c.exponent), 0);
        EXPECT_NE(rsa::decrypt(std::vector<unsigned char>(128), output, c.modulus, c.exponent), 0);
    }
}

TEST(RSAEncryptDecrypt, RoundTripAcrossBlockBoundaries)
{
    l2encdec::Params params{};
    ASSERT_TRUE(l2encdec::init_params(params, 413));
    for (size_t size : {1u, 124u, 125u, 4097u})
    {
        SCOPED_TRACE(size);
        std::vector<unsigned char> input(size), encrypted, decrypted;
        for (size_t i = 0; i < size; ++i)
            input[i] = static_cast<unsigned char>(i * 37);
        ASSERT_EQ(rsa::encrypt(input, encrypted, params.rsa_modulus, params.rsa_public_exponent), 0);
        ASSERT_EQ(rsa::decrypt(encrypted, decrypted, params.rsa_modulus, params.rsa_private_exponent), 0);
        EXPECT_EQ(decrypted, input);
    }
}

TEST(RSAEncryptDecrypt, EmptyCiphertextStillValidatesKeys)
{
    std::vector<unsigned char> output{'x'};
    EXPECT_EQ(rsa::decrypt({}, output, "invalid", "1"), -2);
    EXPECT_EQ(output, std::vector<unsigned char>{'x'});
    EXPECT_EQ(rsa::decrypt({}, output, "101", "1"), 0);
    EXPECT_TRUE(output.empty());
}

TEST(RSAEncryptDecrypt, DecryptRejectsBlockNotBelowModulus)
{
    l2encdec::Params params{};
    ASSERT_TRUE(l2encdec::init_params(params, 413));
    std::vector<unsigned char> block(128, 0xFF), dec;
    EXPECT_NE(rsa::decrypt(block, dec, params.rsa_modulus, params.rsa_private_exponent), 0);
}
