# Sending the album cover from your iPhone

How it works: **tap the clip's top button**, and it turns Wi-Fi on for 30 seconds. In that time, **share the song from Spotify** to a Shortcut on your iPhone. The Shortcut looks up the song's album cover, shrinks it to a small JPEG and sends it to the clip. The clip shows it, saves it, and switches Wi-Fi straight back off.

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

**Where:** in the **Shortcuts** app on your iPhone. It comes with iOS (white squares on a blue-and-pink icon); if you've deleted it, it's free in the App Store. You can also build it in the Shortcuts app on your Mac, and it syncs to your iPhone through iCloud.

**How it finds the cover:** you share the song from Spotify to the Shortcut. The Shortcut gives the song link to Spotify's public [oEmbed](https://oembed.com/) address (`https://open.spotify.com/oembed`), which replies with a link to the 300 × 300 album cover. No Spotify login or developer account is needed. (Shortcuts has no "what's playing in Spotify" action; that only exists for Apple Music.)

In the Shortcuts app, tap **+** to make a new Shortcut and name it, for example **Send to clip**.

**Set it up to appear when you share from Spotify:** tap the ⓘ (Shortcut details) button and turn on **Show in Share Sheet**. Then, at the top of the Shortcut, set what it receives to **URLs** and **Text** (untick the other types).

**Add these actions in order** (use the search bar at the bottom to find each one):

1. **Get URLs from Input**, with Shortcut Input. This pulls the song link out of whatever Spotify shares.
2. **Text**: type `https://open.spotify.com/oembed?url=`, then insert the **URLs** variable straight after the `=` (tap the variable bar above the keyboard).
3. **Get Contents of URL**, with that Text. This asks Spotify about the song.
4. **Get Dictionary Value**: Get **Value** for **`thumbnail_url`** in Contents of URL. That's the cover's link.
5. **Get Contents of URL**, with the Dictionary Value. This downloads the cover.
6. **Resize Image**: Contents of URL to width **170** and height **170**.
7. **Convert Image**: Resized Image to **JPEG**. Tap the arrow to show more options: Quality about **70%**, **Preserve Metadata** off.
8. **Wait** 10 seconds. If your Shortcut turns the hotspot on itself, this gives the clip time to join it. The Spotify steps above already ran during part of that time.
9. **Get Contents of URL**: `http://172.20.10.5/cover`, using the address shown in brackets on the clip's countdown screen. Tap **Show More**:
   - Method **POST**
   - Request Body **Form**
   - **Add new field**, choose type **File** (not Text), name it `cover`, and pick **Converted Image** as its value. If you change the type later, pick Converted Image again: changing the type can clear it.
10. **Show Result**, with Contents of URL. Shows `Cover updated`, or what went wrong.

Exact labels can differ slightly between iOS versions, but every action above is built into Shortcuts.

The first time it runs, iOS asks to let Shortcuts **find devices on your local network**. Tap **Allow**.

## 3. Use it

1. **Tap the clip's top button.** It says "Run your Shortcut" and counts down from 30.
2. **In Spotify**, on the song that's playing, tap **⋯** (or the share icon) > **Share** > **More** (or **⋯**) and pick **Send to clip**.

The first time, you may need to scroll the share sheet's app list or tap **Edit Actions** to add the Shortcut to your favourites, so it's one tap from then on.

## If it doesn't work

| Clip or Shortcut says | Try |
| --- | --- |
| "No Wi-Fi set up" | `secrets.h` is missing. See step 1. |
| "No Wi-Fi found" | Is the network on? For the hotspot, turn on Maximize Compatibility and open the hotspot settings screen. |
| Shortcut times out | Use the IP address shown on the clip's screen, not `hairclip.local`. Over an iPhone hotspot the name often can't be looked up. |
| Clip's top line says "No file" | The upload step must use Request Body **Form** with a field of type **File**. Text fields, and Request Body File, don't work. |
| "Too big" | Check the Resize Image step is 170 × 170. |
| "Progressive JPEG isn't supported" | Make sure the image goes through **Convert Image** to JPEG. |
| Nothing happens | The 30 seconds may have run out. Tap the clip's button again. |
