#pragma once

#include <string>

// Everything on the clip's screen is shown in lowercase (a style choice; logs
// keep their capitals). Lowercases A-Z and the accented capitals of Latin-1
// (À..Þ, e.g. "É" -> "é") inside UTF-8 text, leaving everything else alone.
// Pure logic; see test/test_lowercase.
inline std::string toLowerUtf8(const std::string &in) {
    std::string out = in;
    for (size_t i = 0; i < out.size(); i++) {
        unsigned char c = out[i];
        if (c >= 'A' && c <= 'Z') {
            out[i] = (char)(c + 32);
        } else if (c == 0xC3 && i + 1 < out.size()) {
            // U+00C0..U+00DE are C3 80..C3 9E in UTF-8; their lowercase forms
            // are 0x20 higher. U+00D7 (×) is a multiplication sign, not a letter.
            unsigned char next = out[i + 1];
            if (next >= 0x80 && next <= 0x9E && next != 0x97) {
                out[i + 1] = (char)(next + 0x20);
            }
            i++;
        }
    }
    return out;
}
