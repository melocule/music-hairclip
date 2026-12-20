#pragma once

#include <stddef.h>
#include <string.h>
#include <string>

// Finds the artist in a Spotify song page (the HTML at
// open.spotify.com/track/...). Each artist has a tag like
//   <meta name="music:musician_description" content="mamomo"/>
// which reads the same whatever language the page is in. Pure logic with
// no Arduino dependencies; see test/test_song_page.

// All artists, joined with ", " ("Queen, David Bowie"), still HTML-encoded
// (decode with decodeHtmlEntities). Empty if the page has no such tag.
inline std::string findArtists(const char *page, size_t len) {
    static const char KEY[] = "musician_description\" content=\"";
    const size_t keyLen = sizeof(KEY) - 1;
    std::string artists;
    const char *end = page + len;
    const char *p = page;
    while (p + keyLen <= end) {
        // memchr + memcmp rather than strstr: the page isn't NUL-terminated.
        const char *hit = (const char *)memchr(p, KEY[0], end - p);
        if (!hit || hit + keyLen > end) {
            break;
        }
        if (memcmp(hit, KEY, keyLen) != 0) {
            p = hit + 1;
            continue;
        }
        const char *start = hit + keyLen;
        const char *close = (const char *)memchr(start, '"', end - start);
        if (!close) {
            break;
        }
        std::string name(start, close - start);
        if (!name.empty() && artists.find(name) == std::string::npos) {
            if (!artists.empty()) artists += ", ";
            artists += name;
        }
        p = close + 1;
    }
    return artists;
}
