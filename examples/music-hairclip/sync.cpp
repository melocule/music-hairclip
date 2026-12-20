#include "sync.h"

#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiMulti.h>

#include "SongPage.h"
#include "SyncWindow.h"
#include "cover.h"
#include "fonts.h"

#if __has_include("secrets.h")
#include "secrets.h"
#define HAVE_WIFI_NETWORKS 1
#else
#define HAVE_WIFI_NETWORKS 0
#endif

// The Shortcut sends to http://hairclip.local/cover (this name is announced
// on the network with mDNS, the same system AirPrint and AirPlay use).
static const char *HOSTNAME = "hairclip";
static const uint32_t CONNECT_TIMEOUT_MS = 10000;
// An iPhone hotspot often isn't advertising yet when the clip first looks
// (it wakes up when the Personal Hotspot screen is opened), so search a few
// times before giving up.
static const int CONNECT_ATTEMPTS = 3;

static SyncWindow window(SYNC_WINDOW_MS);
static WebServer server(80);
static bool serverRunning = false;
static uint32_t shownSecondsLeft = 0;
// Latest thing that happened during the window, shown at the top of the
// countdown screen so problems can be diagnosed without a computer.
static String lastEvent;

static void setEvent(const String &event)
{
    lastEvent = event;
    shownSecondsLeft = 0;  // force the countdown screen to redraw
    Serial.println(event);
}

// The upload arrives in chunks; they're collected here (in the board's
// extra PSRAM memory) until the whole file is in.
static uint8_t *uploadBuf = nullptr;
static size_t uploadLen = 0;
static bool uploadTooBig = false;

// The Spotify song page, sent as a file field named "page", so the clip can
// find the artist in it (Shortcuts can't reliably search a page's hidden
// tags itself). Optional; kept apart from the cover.
static const size_t PAGE_MAX_BYTES = 1024 * 1024;  // a song page is ~320 KB
static uint8_t *pageBuf = nullptr;
static size_t pageLen = 0;
static bool pageTooBig = false;
static bool receivingPage = false;  // which file the current chunks belong to
static bool coverReceived = false;
static TFT_eSPI *screen = nullptr;

static void drawStatus(TFT_eSPI &tft, const char *line1, const String &line2, uint32_t secondsLeft)
{
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    useTitleFont(tft);
    drawText(tft, line1, tft.width() / 2, 52);
    useBodyFont(tft);
    drawText(tft, line2, tft.width() / 2, 96);
    if (secondsLeft > 0) {
        useTitleFont(tft);
        drawText(tft, String(secondsLeft) + "s", tft.width() / 2, 138);
    }
}

#if HAVE_WIFI_NETWORKS
// After a failed connection: scan, and show (and log over USB) whether each
// network from secrets.h was seen, plus what else is nearby. Seen-but-failed
// points at the password; not seen points at the hotspot being off, hidden
// or on 5 GHz (which the ESP32 can't receive).
static void showWhyNoWifi(TFT_eSPI &tft)
{
    int n = WiFi.scanNetworks();
    Serial.printf("Wi-Fi: couldn't connect (status %d). %d networks visible:\n", WiFi.status(), n);
    for (int i = 0; i < n; i++) {
        Serial.printf("  ch %2d  %4d dBm  [%s]\n", WiFi.channel(i), WiFi.RSSI(i), WiFi.SSID(i).c_str());
    }

    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(TL_DATUM);
    int y = 2;
    useTitleFont(tft);
    drawText(tft, "No Wi-Fi connection", 4, y);
    y += 40;
    useBodyFont(tft);
    for (const WifiNetwork &net : WIFI_NETWORKS) {
        bool seen = false;
        for (int i = 0; i < n; i++) {
            if (WiFi.SSID(i) == net.ssid) {
                seen = true;
            }
        }
        // Seen now doesn't mean the password is wrong: the hotspot may only
        // have come on after the clip's last search.
        String line = String(net.ssid) + (seen ? ": seen now, tap again" : ": not seen");
        Serial.println("  secrets.h " + line);
        drawText(tft, line, 4, y);
        y += 24;
    }
    drawText(tft, "Nearby:", 4, y);
    y += 24;
    for (int i = 0; i < n && y < tft.height() - 22; i++) {
        drawText(tft, "   " + WiFi.SSID(i), 4, y);
        y += 22;
    }
    WiFi.scanDelete();
}
#endif

static void stopWifi()
{
    if (serverRunning) {
        server.stop();
        MDNS.end();
        serverRunning = false;
    }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    free(uploadBuf);
    uploadBuf = nullptr;
    free(pageBuf);
    pageBuf = nullptr;
}

// ---- Web server handlers ---------------------------------------------------

static void handleUploadChunk()
{
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
        receivingPage = up.name == "page";
        if (receivingPage) {
            pageLen = 0;
            pageTooBig = false;
            if (!pageBuf) {
                pageBuf = (uint8_t *)ps_malloc(PAGE_MAX_BYTES);
            }
            return;
        }
        setEvent("Receiving cover via " + server.hostHeader());
        uploadLen = 0;
        uploadTooBig = false;
        if (!uploadBuf) {
            uploadBuf = (uint8_t *)ps_malloc(COVER_MAX_BYTES);
        }
    } else if (up.status == UPLOAD_FILE_WRITE) {
        uint8_t *buf = receivingPage ? pageBuf : uploadBuf;
        size_t &len = receivingPage ? pageLen : uploadLen;
        bool &tooBig = receivingPage ? pageTooBig : uploadTooBig;
        size_t max = receivingPage ? PAGE_MAX_BYTES : COVER_MAX_BYTES;
        if (!buf || len + up.currentSize > max) {
            tooBig = true;
            return;
        }
        memcpy(buf + len, up.buf, up.currentSize);
        len += up.currentSize;
    }
}

static void handleUploadDone()
{
    // This request's page, if any; reset so the next request starts clean.
    size_t gotPage = pageTooBig ? 0 : pageLen;
    bool gotPageTooBig = pageTooBig;
    pageLen = 0;
    pageTooBig = false;
    Serial.printf("Upload: %u bytes%s\n", (unsigned)uploadLen, uploadTooBig ? " (too big)" : "");
    if (uploadTooBig) {
        server.send(413, "text/plain", "Too big. Resize the image to 170x170.");
        return;
    }
    if (uploadLen == 0) {
        // Say what did arrive, e.g. the field was sent as text, not a file.
        String got = "No file. ";
        if (server.args() == 0) {
            got += "Type: " + server.header("Content-Type").substring(0, 30);
        }
        for (int i = 0; i < server.args(); i++) {
            got += server.argName(i) + "=" + String(server.arg(i).length()) + " chars ";
        }
        setEvent(got);
        server.send(400, "text/plain", "No image received. Send it as a form file field.");
        return;
    }
    // Optional text fields sent alongside the cover (Shortcuts send UTF-8).
    String title = server.arg("title"), artist = server.arg("artist");
    if (artist.length() == 0 && gotPage > 0) {
        artist = findArtists((const char *)pageBuf, gotPage).c_str();
    }
    Serial.printf("Upload: title \"%s\", artist \"%s\"\n", title.c_str(), artist.c_str());
    const char *err = coverShowAndSave(*screen, uploadBuf, uploadLen, title, artist);
    if (err) {
        setEvent(String("Refused: ") + err);
        server.send(400, "text/plain", err);
        return;
    }
    // Say which fields arrived, so the Shortcut's Show Result can tell a
    // missing or empty title/artist field apart from one with a wrong name.
    String reply = "Cover updated. Title: \"" + title + "\", artist: \"" + artist + "\". Page: " + String(gotPage) + " bytes" + (gotPageTooBig ? " (too big)" : "") + ". Fields received:";
    for (int i = 0; i < server.args(); i++) {
        reply += " " + server.argName(i) + " (" + String(server.arg(i).length()) + " chars)";
    }
    Serial.println("Upload: " + reply);
    server.send(200, "text/plain", reply);
    coverReceived = true;  // syncLoop() turns Wi-Fi off after this reply
}

static void handleRoot()
{
    setEvent("GET / via " + server.hostHeader());
    server.send(200, "text/plain", "music-hairclip is ready for a cover");
}

static void handleNotFound()
{
    setEvent(String(server.method() == HTTP_POST ? "POST " : "GET ") + server.uri() + ": wrong address");
    server.send(404, "text/plain", "Send the cover to /cover");
}

// ---- Public functions ------------------------------------------------------

void syncStart(TFT_eSPI &tft)
{
    screen = &tft;
    window.open(millis());
    shownSecondsLeft = 0;
    if (serverRunning) {
        return;  // already connected: just restarted the countdown
    }

#if !HAVE_WIFI_NETWORKS
    drawStatus(tft, "No Wi-Fi set up", "Add secrets.h and reflash", 0);
    delay(3000);
    window.close();
    coverDrawSaved(tft);
    return;
#else
    drawStatus(tft, "Sync", "Connecting to Wi-Fi...", 0);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFiMulti multi;
    for (const WifiNetwork &n : WIFI_NETWORKS) {
        multi.addAP(n.ssid, n.password);
    }
    bool connected = false;
    for (int attempt = 1; attempt <= CONNECT_ATTEMPTS && !connected; attempt++) {
        Serial.printf("Wi-Fi: connecting (try %d of %d)...\n", attempt, CONNECT_ATTEMPTS);
        if (attempt > 1) {
            drawStatus(tft, "Sync", "Looking for Wi-Fi (try " + String(attempt) + " of " + String(CONNECT_ATTEMPTS) + ")", 0);
        }
        connected = multi.run(CONNECT_TIMEOUT_MS) == WL_CONNECTED;
    }
    if (!connected) {
        showWhyNoWifi(tft);
        stopWifi();
        delay(10000);  // time to read it
        window.close();
        coverDrawSaved(tft);
        return;
    }
    Serial.printf("Wi-Fi: connected to [%s], IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    // Wi-Fi normally naps between beacons to save power, which can make it slow
    // to notice incoming requests. It's only on for 30 seconds, so keep it
    // fully awake while it is.
    WiFi.setSleep(false);

    // Start the 30 seconds now, not at the tap: joining a phone hotspot can
    // take 10+ seconds, which shouldn't eat into the time to run the Shortcut.
    window.open(millis());
    lastEvent = "Waiting for phone...";
    MDNS.begin(HOSTNAME);
    MDNS.addService("http", "tcp", 80);
    server.on("/", HTTP_GET, handleRoot);
    server.on("/cover", HTTP_POST, handleUploadDone, handleUploadChunk);
    server.onNotFound(handleNotFound);
    const char *headers[] = {"Content-Type"};
    server.collectHeaders(headers, 1);
    server.begin();
    serverRunning = true;
    coverReceived = false;
#endif
}

void syncLoop(TFT_eSPI &tft)
{
    if (!window.isOpen() && !serverRunning) {
        return;
    }
    if (serverRunning) {
        server.handleClient();
    }
    if (coverReceived) {
        coverReceived = false;
        window.close();
        delay(100);  // let the "Cover updated" reply finish sending
        stopWifi();
        return;  // the new cover is already on screen
    }
    if (window.timedOut(millis())) {
        Serial.println("Sync window ended with no cover");
        stopWifi();
        coverDrawSaved(tft);
        return;
    }
    uint32_t left = window.secondsLeft(millis());
    if (left != shownSecondsLeft) {
        shownSecondsLeft = left;
        String where = String(HOSTNAME) + ".local  (" + WiFi.localIP().toString() + ")";
        drawStatus(tft, "Run your Shortcut", where, left);
        tft.setTextDatum(TC_DATUM);
        useBodyFont(tft);
        drawText(tft, lastEvent, tft.width() / 2, 2);
    }
}
