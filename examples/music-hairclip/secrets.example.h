#pragma once

// Copy this file to secrets.h (same folder) and fill in your networks.
// secrets.h is listed in .gitignore, so your passwords never go to GitHub.
//
// During a sync the clip joins whichever of these networks it can see.
// Your iPhone's Personal Hotspot works when you're out (its name is in
// Settings > General > About > Name, password in Settings > Personal Hotspot).

struct WifiNetwork {
    const char *ssid;
    const char *password;
};

static const WifiNetwork WIFI_NETWORKS[] = {
    {"Your home Wi-Fi name", "its password"},
    {"Your iPhone's name", "your hotspot password"},
};
