#pragma once

#include <stddef.h>
#include <stdlib.h>
#include <string>
#include <vector>

// Text helpers for the song title and artist. Pure logic with no Arduino
// dependencies; see test/test_text_layout.

// Spotify's page writes some characters as HTML codes, e.g. "Simon &amp;
// Garfunkel". Turn the common ones (and numeric ones like &#39;) back.
inline std::string decodeHtmlEntities(const std::string &in) {
    std::string out;
    for (size_t i = 0; i < in.size(); i++) {
        if (in[i] != '&') {
            out += in[i];
            continue;
        }
        size_t semi = in.find(';', i);
        if (semi == std::string::npos || semi - i > 10) {
            out += in[i];
            continue;
        }
        std::string name = in.substr(i + 1, semi - i - 1);
        unsigned long code = 0;
        if (name == "amp") code = '&';
        else if (name == "quot") code = '"';
        else if (name == "apos") code = '\'';
        else if (name == "lt") code = '<';
        else if (name == "gt") code = '>';
        else if (name == "nbsp") code = ' ';
        else if (name.size() > 1 && name[0] == '#') {
            bool hex = name[1] == 'x' || name[1] == 'X';
            code = strtoul(name.c_str() + (hex ? 2 : 1), nullptr, hex ? 16 : 10);
        }
        if (code == 0 || code > 0x10FFFF) {
            out += in[i];  // not something we recognise: leave as is
            continue;
        }
        // Write the character as UTF-8.
        if (code < 0x80) {
            out += (char)code;
        } else if (code < 0x800) {
            out += (char)(0xC0 | (code >> 6));
            out += (char)(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            out += (char)(0xE0 | (code >> 12));
            out += (char)(0x80 | ((code >> 6) & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
        } else {
            out += (char)(0xF0 | (code >> 18));
            out += (char)(0x80 | ((code >> 12) & 0x3F));
            out += (char)(0x80 | ((code >> 6) & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
        }
        i = semi;
    }
    return out;
}

// The clip's font has no accented letters, so swap them for plain ones
// ("Beyoncé" -> "Beyonce") and fancy punctuation for plain ASCII (curly
// quotes, dashes, "..."). Other characters (e.g. Korean) are left alone.
inline std::string foldAccents(const std::string &in) {
    // Replacements for U+00C0 (À) to U+00FF (ÿ), in order.
    static const char *const latin1[64] = {
        "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
        "D", "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", "Th", "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o", "/", "o", "u", "u", "u", "u", "y", "th", "y"};
    std::string out;
    size_t i = 0;
    while (i < in.size()) {
        unsigned char c = in[i];
        // How many bytes this UTF-8 character takes, and its code point.
        size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        if (i + n > in.size()) n = 1;
        unsigned long cp = n == 1 ? c : (c & (0xFF >> (n + 1)));
        for (size_t k = 1; k < n; k++) cp = (cp << 6) | (in[i + k] & 0x3F);

        const char *rep = nullptr;
        if (cp >= 0xC0 && cp <= 0xFF) rep = latin1[cp - 0xC0];
        else if (cp == 0xA0) rep = " ";                     // no-break space
        else if (cp == 0x2018 || cp == 0x2019) rep = "'";   // ‘ ’
        else if (cp == 0x201C || cp == 0x201D) rep = "\""; // “ ”
        else if (cp == 0x2013 || cp == 0x2014) rep = "-";   // – —
        else if (cp == 0x2026) rep = "...";                 // …
        else if (cp == 0xB7 || cp == 0x2022) rep = "-";     // · •
        if (rep) out += rep;
        else out.append(in, i, n);
        i += n;
    }
    return out;
}

// Splits `text` into at most `maxLines` lines no wider than `maxWidth`,
// breaking at spaces. A word too long for a line is broken mid-word. If the
// text doesn't fit, the last line ends in "...". `width(s)` measures a
// string in pixels in the font being used.
template <typename WidthFn>
std::vector<std::string> wrapText(const std::string &text, int maxWidth, size_t maxLines, WidthFn width) {
    std::vector<std::string> lines;
    std::vector<std::string> words;
    std::string word;
    for (char c : text) {
        if (c == ' ') {
            if (!word.empty()) words.push_back(word);
            word.clear();
        } else {
            word += c;
        }
    }
    if (!word.empty()) words.push_back(word);

    std::string line;
    bool truncated = false;
    for (size_t w = 0; w < words.size() && !truncated; w++) {
        std::string candidate = line.empty() ? words[w] : line + " " + words[w];
        if (width(candidate) <= maxWidth) {
            line = candidate;
            continue;
        }
        if (!line.empty()) {
            lines.push_back(line);
            line.clear();
            if (lines.size() == maxLines) {
                truncated = true;
                break;
            }
            w--;  // retry this word on the new line
            continue;
        }
        // A single word wider than the line: break it, keeping UTF-8
        // characters whole (continuation bytes start with binary 10).
        std::string rest = words[w];
        while (!rest.empty() && width(rest) > maxWidth) {
            size_t cut = rest.size();
            while (cut > 1 && width(rest.substr(0, cut)) > maxWidth) {
                cut--;
                while (cut > 1 && ((unsigned char)rest[cut] & 0xC0) == 0x80) cut--;
            }
            lines.push_back(rest.substr(0, cut));
            rest = rest.substr(cut);
            if (lines.size() == maxLines) {
                truncated = !rest.empty() || w + 1 < words.size();
                break;
            }
        }
        if (!truncated) line = rest;
    }
    if (!truncated && !line.empty()) {
        if (lines.size() < maxLines) {
            lines.push_back(line);
        } else {
            truncated = true;
        }
    }
    if (truncated && !lines.empty()) {
        // Make room for "..." on the last line.
        std::string &last = lines.back();
        const std::string full = last;
        while (!last.empty() && width(last + "...") > maxWidth) {
            last.pop_back();
            while (!last.empty() && ((unsigned char)last.back() & 0xC0) == 0x80) last.pop_back();
            if (!last.empty() && ((unsigned char)last.back() & 0xC0) == 0xC0) last.pop_back();
        }
        // If that cut a word in half, end at the previous word instead
        // ("three..." rather than "three f...").
        bool cutMidWord = last.size() < full.size() && full[last.size()] != ' ';
        size_t space = last.rfind(' ');
        if (cutMidWord && space != std::string::npos) {
            last.erase(space);
        }
        // No dangling separators before the dots ("bowie..." not "bowie,...").
        while (!last.empty() && (last.back() == ' ' || last.back() == ',' || last.back() == '-')) last.pop_back();
        last += "...";
    }
    return lines;
}
