# Sending the album cover from your iPhone

How it works: **tap the clip's top button**, and it turns Wi-Fi on for 30 seconds. **Run the Shortcut** on your iPhone in that time. The Shortcut finds the album art for the song Spotify is playing, shrinks it to a small JPEG and sends it to the clip. The clip shows it, saves it, and switches Wi-Fi straight back off.

Wi-Fi is only on during those 30 seconds (less if the cover arrives sooner), because it's the biggest battery drain on the board.

## What the clip expects

| | |
| --- | --- |
| Address | `http://hairclip.local/cover` (or the IP address shown on the clip's screen) |
| Method | `POST`, as a form with one file field (any name) |
| Format | Baseline JPEG (what iOS's **Convert Image** makes; *progressive* JPEGs are refused) |
| Size | **170 × 170 pixels**, the full height of the 320 × 170 screen. Smaller works too (it's centred); larger is refused. |
| File size | Up to 100 KB. A 170 × 170 JPEG at 70% quality is about 10 KB. |

The clip replies with `Cover updated`, or a sentence saying what was wrong.

## 1. Put your Wi-Fi details on the clip

The clip has to join a network that your iPhone is also on. Use your home Wi-Fi, your iPhone's **Personal Hotspot** (works anywhere), or both.

1. Copy `examples/music-hairclip/secrets.example.h` to `examples/music-hairclip/secrets.h`.
2. Fill in the network names and passwords. `secrets.h` is in `.gitignore`, so it never goes to GitHub.
3. Upload the firmware again.

For the hotspot:

- The network name is your iPhone's name (**Settings > General > About > Name**). The password is in **Settings > Personal Hotspot**.
- Turn on **Maximize Compatibility** in **Settings > Personal Hotspot**. The ESP32 only speaks 2.4 GHz Wi-Fi, and this setting makes the hotspot use it.
- iOS sometimes stops advertising the hotspot when nothing's connected. If the clip says "No Wi-Fi found", open the Personal Hotspot settings screen and tap the clip's button again.

## 2. Build the Shortcut

There are two ways to find out which song is playing. Spotify doesn't give Shortcuts a "current song" action (that only exists for Apple Music), so:

- **Option A, automatic:** asks Spotify's Web API what you're playing. One-time developer setup (about 10 minutes), then it's a single tap or Back Tap.
- **Option B, no setup:** you share the song from Spotify to the Shortcut. A few more taps each time.

### Option A: Spotify Web API (automatic)

**One-time setup**

1. Go to the [Spotify Developer Dashboard](https://developer.spotify.com/dashboard), log in and **Create app**.
   - Redirect URI: `http://127.0.0.1:8888/callback`
   - API: **Web API**
   - Note the **Client ID** and **Client secret**.
   - Spotify has been tightening its rules for new developer apps. If it won't let you create one, use Option B.
2. Open this in a browser, with your Client ID in place of `CLIENT_ID`, and approve:

   ```
   https://accounts.spotify.com/authorize?client_id=CLIENT_ID&response_type=code&redirect_uri=http%3A%2F%2F127.0.0.1%3A8888%2Fcallback&scope=user-read-currently-playing
   ```

   The browser then fails to load a page. That's expected. Copy the part of the address after `code=`.
3. Swap that code for a long-lived **refresh token** (on your Mac, in Terminal):

   ```bash
   curl -s -X POST https://accounts.spotify.com/api/token -u "CLIENT_ID:CLIENT_SECRET" -d grant_type=authorization_code -d code=THE_CODE -d redirect_uri=http://127.0.0.1:8888/callback
   ```

   Copy the `refresh_token` value from the reply. Treat it like a password: anyone with it and your app's secret can see what you're playing.

**The Shortcut** (in the Shortcuts app, **+**, then add these actions in order):

1. **Text**: `CLIENT_ID:CLIENT_SECRET`, then **Base64 Encode** it.
2. **Get Contents of URL**: `https://accounts.spotify.com/api/token`
   - Method **POST**
   - Header `Authorization` = `Basic ` followed by the Base64 Encoded result
   - Request Body **Form**: `grant_type` = `refresh_token`, `refresh_token` = your refresh token
3. **Get Dictionary Value** `access_token` from Contents of URL.
4. **Get Contents of URL**: `https://api.spotify.com/v1/me/player/currently-playing`
   - Header `Authorization` = `Bearer ` followed by the Dictionary Value
5. **Get Dictionary Value** `item.album.images` from Contents of URL.
6. **Get Item from List**: Item at Index **2**. Spotify lists the sizes largest first (640, 300, 64 pixels), and 300 is plenty to shrink to 170.
7. **Get Dictionary Value** `url` from Item from List.
8. Continue with **Send it to the clip** below, starting from this URL.

If nothing is playing, step 4 returns nothing and step 5 fails. That's harmless.

### Option B: share from Spotify (no setup)

1. In the Shortcut's settings (ⓘ), turn on **Show in Share Sheet** and set it to receive **URLs**.
2. **Get Contents of URL**: `https://open.spotify.com/oembed?url=` followed by **Shortcut Input**.
3. **Get Dictionary Value** `thumbnail_url` from Contents of URL.
4. Continue with **Send it to the clip** below, starting from this URL.

To use it, in Spotify tap **⋯ > Share > More** and pick the Shortcut.

### Send it to the clip (both options)

1. **Get Contents of URL**: the image URL from above. This downloads the cover.
2. **Resize Image**: width **170**, height **170**.
3. **Convert Image** to **JPEG**, quality about **70%**, **Preserve Metadata** off.
4. **Get Contents of URL**: `http://hairclip.local/cover`
   - Method **POST**
   - Request Body **Form**, add a **File** field named `cover` = Converted Image
5. **Show Result**: Contents of URL. Shows `Cover updated`, or what went wrong.

The first time it runs, iOS asks to let Shortcuts **find devices on your local network**. Tap **Allow**.

## 3. Make it quick to run

Any of these works:

- **Back Tap:** Settings > Accessibility > Touch > Back Tap > Double Tap > your Shortcut.
- The **Action button** (iPhone 15 Pro and later).
- A Shortcuts widget on the Lock Screen or Home Screen.

So the routine is: **tap the clip's top button, then double-tap the back of your phone.**

## If it doesn't work

| Clip or Shortcut says | Try |
| --- | --- |
| "No Wi-Fi set up" | `secrets.h` is missing. See step 1. |
| "No Wi-Fi found" | Is the network on? For the hotspot, turn on Maximize Compatibility and open the hotspot settings screen. |
| Shortcut can't find `hairclip.local` | Use the IP address shown on the clip's screen instead, e.g. `http://172.20.10.2/cover`. On the hotspot it's usually the same each time. |
| "Too big" | Check the Resize Image step is 170 × 170. |
| "Progressive JPEG isn't supported" | Make sure the image goes through **Convert Image** to JPEG. |
| Nothing happens | The 30 seconds may have run out. Tap the clip's button again. |
