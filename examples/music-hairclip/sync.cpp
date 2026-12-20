#include "sync.h"

#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiMulti.h>

#include "SyncWindow.h"
#include "cover.h"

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

static SyncWindow window(SYNC_WINDOW_MS);
static WebServer server(80);
static bool serverRunning = false;
static uint32_t shownSecondsLeft = 0;

// The upload arrives in chunks; they're collected here (in the board's
// extra PSRAM memory) until the whole file is in.
static uint8_t *uploadBuf = nullptr;
static size_t uploadLen = 0;
static bool uploadTooBig = false;
static bool coverReceived = false;
static TFT_eSPI *screen = nullptr;

static void drawStatus(TFT_eSPI &tft, const char *line1, const String &line2, uint32_t secondsLeft)
{
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.drawString(line1, tft.width() / 2, 50, 4);
    tft.drawString(line2, tft.width() / 2, 95, 2);
    if (secondsLeft > 0) {
        tft.drawString(String(secondsLeft) + "s", tft.width() / 2, 135, 4);
    }
}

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
}

// ---- Web server handlers ---------------------------------------------------

static void handleUploadChunk()
{
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
        uploadLen = 0;
        uploadTooBig = false;
        if (!uploadBuf) {
            uploadBuf = (uint8_t *)ps_malloc(COVER_MAX_BYTES);
        }
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (!uploadBuf || uploadLen + up.currentSize > COVER_MAX_BYTES) {
            uploadTooBig = true;
            return;
        }
        memcpy(uploadBuf + uploadLen, up.buf, up.currentSize);
        uploadLen += up.currentSize;
    }
}

static void handleUploadDone()
{
    if (uploadTooBig) {
        server.send(413, "text/plain", "Too big. Resize the image to 170x170.");
        return;
    }
    if (uploadLen == 0) {
        server.send(400, "text/plain", "No image received. Send it as a form file field.");
        return;
    }
    const char *err = coverShowAndSave(*screen, uploadBuf, uploadLen);
    if (err) {
        server.send(400, "text/plain", err);
        return;
    }
    server.send(200, "text/plain", "Cover updated");
    coverReceived = true;  // syncLoop() turns Wi-Fi off after this reply
}

static void handleRoot()
{
    server.send(200, "text/plain", "music-hairclip is ready for a cover");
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
    if (multi.run(CONNECT_TIMEOUT_MS) != WL_CONNECTED) {
        drawStatus(tft, "No Wi-Fi found", "Is your network or hotspot on?", 0);
        stopWifi();
        delay(3000);
        window.close();
        coverDrawSaved(tft);
        return;
    }
    MDNS.begin(HOSTNAME);
    MDNS.addService("http", "tcp", 80);
    server.on("/", HTTP_GET, handleRoot);
    server.on("/cover", HTTP_POST, handleUploadDone, handleUploadChunk);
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
        stopWifi();
        coverDrawSaved(tft);
        return;
    }
    uint32_t left = window.secondsLeft(millis());
    if (left != shownSecondsLeft) {
        shownSecondsLeft = left;
        String where = String(HOSTNAME) + ".local  (" + WiFi.localIP().toString() + ")";
        drawStatus(tft, "Run your Shortcut", where, left);
    }
}
