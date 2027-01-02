#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>

// https://gist.github.com/Miouyouyou/864130e8734afe3f806512b14022226f#file-codepoint_to_utf8_seq-c-L65
size_t u32_to_utf8(char32_t code, std::array<char, 5> string) {
  if (code < 0x80) {
    string[0] = static_cast<char>(code);
    string[1] = '\0';
    return 1;
  } else if (code < 0x800) {  // 00000yyy yyxxxxxx
    string[0] = static_cast<char>(0b11000000 | (code >> 6));
    string[1] = static_cast<char>(0b10000000 | (code & 0x3f));
    string[2] = '\0';
    return 2;
  } else if (code < 0x10000) {  // zzzzyyyy yyxxxxxx
    string[0] = static_cast<char>(0b11100000 | (code >> 12));  // 1110zzz
    string[1] =
        static_cast<char>(0b10000000 | ((code >> 6) & 0x3f));   // 10yyyyy
    string[2] = static_cast<char>(0b10000000 | (code & 0x3f));  // 10xxxxx
    string[3] = '\0';
    return 3;
  } else if (code < 0x200000) {  // 000uuuuu zzzzyyyy yyxxxxxx
    string[0] = static_cast<char>(0b11110000 | (code >> 18));  // 11110uuu
    string[1] =
        static_cast<char>(0b10000000 | ((code >> 12) & 0x3f));  // 10uuzzzz
    string[2] =
        static_cast<char>(0b10000000 | ((code >> 6) & 0x3f));   // 10yyyyyy
    string[3] = static_cast<char>(0b10000000 | (code & 0x3f));  // 10xxxxxx
    string[4] = '\0';
    return 4;
  } else {
    return 0;  // Invalid code point
  }
}

struct RuneResult {
  char32_t rune;
  size_t bytes;
};

// https://stackoverflow.com/questions/395832/how-to-get-code-point-number-for-a-given-character-in-a-utf-8-string?__cf_chl_tk=Cv8uD_omkw4pMNBuWt8mKI-b5cIt9zaWw_xJNkpiTaAcE2YHxU9wyAbFQYx9D5RIKeeTWg1H1bOoO86qHsljmcM5mQgZssyv9H9m3BbnkVFH51RcS_wBBamBt5IKFePiUvZ0E9BigK7cS2FitKlsLSVLARGO47IfjtQdig
RuneResult utf8_to_u32(const char* str) {
  if (!(str[0] & 0x80)) {  // 0xxxxxxx
    return {.rune = static_cast<char32_t>(str[0]), .bytes = 1};
  } else if ((str[0] & 0xE0) == 0xC0) {  // 110xxxxx
    auto rune = static_cast<char32_t>(((str[0] & 0x1F) << 6) | (str[1] & 0x3F));
    return {.rune = rune, .bytes = 2};
  } else if ((str[0] & 0xF0) == 0xE0) {  // 1110xxxx
    auto rune = static_cast<char32_t>(((str[0] & 0x0F) << 12) |
                                      ((str[1] & 0x3F) << 6) | (str[2] & 0x3F));
    return {.rune = rune, .bytes = 3};
  } else {
    return {.rune = 0, .bytes = 0};
  }
}

void print_char32(char32_t chr) {
  std::array<char, 5> buf;
  if (u32_to_utf8(chr, buf) > 0) {
    std::printf("%s\n", buf.data());
  } else {
    std::printf("<invalid U+%04X>\n", static_cast<unsigned int>(chr));
  }
}

struct RuneIterator {
  const char* str{};
  const size_t length;
  size_t index{};

  std::optional<char32_t> next() {
    if (index >= length) {
      return std::nullopt;
    }

    auto [rune, bytes] = utf8_to_u32(&str[index]);
    if (bytes == 0) {
      return std::nullopt;
    }

    index += bytes;
    return rune;
  }
};

int main() {
  const char* str = "嗒 Kai";
  auto iter = RuneIterator{.str = str, .length = strlen(str), .index = 0};

  while (auto chr = iter.next()) {
    print_char32(*chr);
  }
}
