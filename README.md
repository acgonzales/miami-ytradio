<div align="center">

<img src="assets/app-icon0.png" width="112" alt="Miami YTRadio icon">

# Miami YTRadio

**Your YouTube Music, live on the in-game radio of Miami Simulator, on a jailbroken PS5.**

[![Release](https://img.shields.io/github/v/release/tepaseointenso/miami-ytradio?label=release&color=C9349B)](../../releases/latest)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-7B208F)](LICENSE)
![Platform: PS5](https://img.shields.io/badge/platform-PS5%20(jailbroken)-3B146B)
![Status: hobby project](https://img.shields.io/badge/status-hobby%20project-FF9B55)

**English** · [Español](README.es.md)

<img src="docs/images/wheel-en.jpg" width="90%" alt="The station on the radio wheel: a Metallica album with its cover, song, artist, shuffle and L2 / R2">

</div>

---

## Contents

- [What it is](#what-it-is)
- [Features](#features)
- [Requirements](#requirements)
- [Compatibility with other mods and patches](#compatibility-with-other-mods-and-patches)
- [Installation](#installation)
- [How to use it](#how-to-use-it)
- [Troubleshooting](#troubleshooting)
- [Known limitations](#known-limitations)
- [Building from source](#building-from-source)
- [About this project](#about-this-project)
- [Credits and license](#credits-and-license)

## What it is

Miami YTRadio is a payload for jailbroken PS5 consoles that adds **one more station to the radio wheel of Miami
Simulator**, both in vehicles and when your character listens with headphones in the game. The station plays **YouTube Music**: your own playlists, your liked songs, public playlists, or any song
you search for.

The console does all the work: it finds, downloads and decodes the music itself, so no computer has to stay on. You
control it from a web page the PS5 serves, on your phone, your computer or the console's own browser.

**No account needed:** it works without signing in to anything. Search for any song or paste a link and it plays.
Signing in with your YouTube account is optional: it adds your own playlists, and in the future it may also allow
better sound quality.

## Features

| | |
|---|---|
| 📻 **A station of its own** | The last station on the wheel, named after the playlist that is playing, and its icon is the cover of that playlist (or of the podcast, or the picture of the GTA station). Like the game's own stations, the wheel shows the song and the artist under the playlist name, plus the controls. |
| 🔐 **Your YouTube account** *(optional)* | Sign in with a TV code, with no passwords or cookies. Your playlists, private ones and "Liked music" included, appear on the page. In the future it may also allow better sound quality. |
| 🔎 **Song search** | Search for a song or an artist and tap it: it plays right away, then the radio carries on with your playlist. |
| 🔗 **No account needed** | Everything works without signing in: search for songs, or paste a link to a public or unlisted playlist, or to a single song. |
| 🎮 **Controller shortcuts** | With the radio wheel open on the station (**D-pad left** held), **R2** skips to the next song, **L2** goes back, **□ Square** turns shuffle on or off (hold it to *Like* the song) and **△ Triangle** sets the volume (low, medium, high). The text changes at once. The weapon wheel, the trunk and driving never change the song. |
| 📻 **Radios in the game world** | The radios you find around the map play the station too, with the song and the controls. |
| 🔀 **Shuffle** | Plays the playlist in random order, with no repeats. Turn it on from the page or with **□ Square** on the wheel. **R2** / **L2** follow that order too. On a GTA station, it plays the station's songs in random order. |
| 🎙️ **Stations from other games** | Every radio station of every GTA from III to V (105 across 8 games, Liberty City Stories, Vice City Stories and Chinatown Wars included, talk stations and GTA Online ones included), with their DJs and ads, one tap away on the page: the best known are in a row at the top of *What do you want to hear?*, with chips to filter it by game, and the *GTA Radios* tab has all of them. They come from recordings published on YouTube, and the wheel and the page show the real song playing inside each station. |
| 🎧 **Podcasts** | Search for a podcast in the *Podcasts* tab, or paste a YouTube Music podcast link, and it plays like a station: its cover on the wheel, the episode under the podcast's name, and **R2** / **L2** (or *Next* / *Previous* on the page) move to the next / previous episode. The queue lists the episodes, and the radio remembers the episode you were on. |
| ♾️ **Endless radio** | When the queue ends, the radio carries on with similar songs (or other stations, if a station was playing) instead of starting over. Can be turned off on the page. |
| ♥ **Like** | Hold **□ Square** on the wheel, or tap the heart on the page, to add the song to your Liked Music (needs your account). |
| 📋 **Queue and history** | The queue is always in view on the page (beside everything else on a computer, right after "Now playing" on a phone), with the song playing and the next one marked and a search box for long playlists. Move songs up or down, remove them, add a search result to play next, and see the last 50 songs played. |
| 🔔 **Song notifications** *(optional)* | A console notification with each new song. |
| 📱 **Home screen app** | A *Miami YTRadio* tile opens the console's browser with a QR code, so you can set it up from your phone in seconds. |
| 🌐 **English and Spanish** | The page, notifications and wheel texts follow the game's language (the console's until you first open the radio wheel). |

<div align="center"><img src="docs/images/app-qr-en.jpg" width="72%" alt="The home screen app: a QR code to set up the radio from a phone"></div>

## Requirements

| | |
|---|---|
| **Console** | A jailbroken PS5 with an ELF payload loader on port **9021** (for example elfldr) and **kstuff** loaded. It should work on most firmwares: see [Firmware](#firmware) below. ShadowMount or KrakenMount is **not** needed by the payload (only to start the game, if your copy runs from a mounted image). |
| **Game** | **Miami Simulator, `PPSA38500`, version 01.002.001.** Other versions are not supported: the payload detects them and does nothing. |
| **Network** | Internet access on the PS5. Your phone or computer must be on the **same network** as the console to open the settings page. |
| **YouTube account** | **Not needed.** Without one you can use search, public or unlisted playlists, and song links. With one you also get your own playlists. |

### Firmware

Miami YTRadio should work on the vast majority of firmwares, on PS5 and PS5 Pro, as long as there is a working
jailbreak with kstuff. These are confirmed to work:

| Firmware | Status | Notes |
|---|---|---|
| **10.01** | ✅ Confirmed | |
| **11.60** | ✅ Confirmed | |
| **13.20** | ✅ Confirmed | PS5 Pro, kstuff-ng v1.02 |
| **13.40** | ✅ Confirmed | |
| **13.60** | ✅ Confirmed | |
| Others | Should work | With a working jailbreak and kstuff. If you try it, tell us in an issue. |

> [!NOTE]
> Miami YTRadio works on its own. If you also use another radio mod or patch that adds a custom station, turn that
> station off: both use the same hidden station of the game.

## Compatibility with other mods and patches

Since v1.0.5, Miami YTRadio looks for a free spot in the game's memory on its own, so it can run next to other mods
that change the game. Tested with the VI-Patch patches in Patch Manager (PS Patch System) for version 01.002.001 and
with frame generation:

| Patch | Status | Notes |
|---|---|---|
| **No Motion Blur**, **No Bloom**, **No Camera Shake**, **No Vignette**, **No Dark Edges**, **No depth of field**, **No lens flare**, **Skip intro logos**, **Close game fix**, **Weather fix**, **Mandy replaces Lucia**, **Freecam** | ✅ Works | Tested all together with Miami YTRadio. |
| **No clothing** | ✅ Works | The station plays in vehicles. On foot with the headphones on it does **not** play. |
| **Gyro aim** | ✅ Works | Both work at the same time. Needs Miami YTRadio v1.0.3 or later: older versions don't show the station with this patch on. |
| **First person** | ❔ Not confirmed | On my console this patch crashes the game by itself, even without Miami YTRadio, so I couldn't test them together. |
| **Custom radio** (VI-Patch payload) | ❌ Don't combine | Miami YTRadio uses that same hidden station, so the two clash. |
| **ps5-mvfg** (frame generation) | ✅ Works | Needs Miami YTRadio **v1.0.5** or later. Older versions could make the station disappear or the game crash. |
| **Weather fix** + **ps5-mvfg** together | ❌ Don't combine | These two clash with each other, even without Miami YTRadio (black screen or the console shuts down). If you use ps5-mvfg, turn off the Weather fix and use the *Dynamic weather* option in ps5-mvfg's own menu instead. |
| All the others | ❔ Should work | Not tried in game yet, but none of them writes to the parts of the game Miami YTRadio changes. |

Tried another patch? Open an issue and say how it went, and it will be added to this table.

## Installation

1. **Download** `miami-ytradio.elf` from the [latest release](../../releases/latest).
2. **Send it to the console** through your payload loader on port 9021. Any of these works:
   - a payload sender app on your computer (for example PS5Upload);
   - your payload manager on the console;
   - from a terminal:
     ```bash
     nc <PS5-IP> 9021 < miami-ytradio.elf
     ```
   You can send it before or after starting the game.
3. **Wait for the notification.** The PS5 shows the settings address, for example `http://192.168.1.50:9201`.
   The first time, a **Miami YTRadio** tile also appears on the home screen.
4. *(Optional)* **Autoload.** To have it start by itself after each jailbreak, add it to your payload manager's
   autoload list.

**Payload Manager repository:** you can also add this project as a repository in Payload Manager, so it shows up
there with its updates. Add a new source with this address:

```
https://raw.githubusercontent.com/tepaseointenso/miami-ytradio/main/payloads.json
```

**Updating:** send the new version the same way. It replaces the running copy by itself: you don't need to restart
the game, and the station is never duplicated. Saving your game first is still a good idea.

## How to use it

### 1. Open the settings page

Use any of these:
- **From your phone:** open the *Miami YTRadio* tile on the PS5 home screen and scan the QR code.
- **From a computer or phone:** type the address from the notification, for example `http://192.168.1.50:9201`.
- **On the console:** open the tile and press *Set it up here, on the console*.

### 2. Choose what plays

| Tab | What to do |
|---|---|
| **My playlists** | Press **Connect with YouTube**, open the address shown on your phone, enter the code and allow access. Your playlists appear; tap one to play it. The repeat button on a playlist marks it for the wheel's held **R2 / L2** cycle. |
| **Search** | Type a song or an artist and tap a result. It plays now, then the radio goes back to your playlist. |
| **Podcasts** | Search for a podcast and tap it. It starts at the top of its list (usually the newest episode); **R2** or *Next* moves to the following one. |
| **Paste a link** | Paste a YouTube or YouTube Music link to a playlist, a podcast or a song and press **Play**. |

### 3. Listen in the game

Get in a vehicle, or put on your character's headphones, and open the radio wheel. **The station is the last one on the wheel.** From the settings page you
can pause, skip, turn on shuffle, change the volume or pick a song from the queue at any time.

Like a real radio station, the music keeps going when you are not listening: get out of the car for a while and,
when you tune in again, it is further along the song (or on another one). Pausing the game pauses it too.

Hold **D-pad left** to open the radio wheel. While it is open on the station, **R2** / **L2** change the song and
**□ Square** turns shuffle on or off (held for a second, it *Likes* the song). In a vehicle or with headphones, **△ Triangle** switches between low, medium and
high volume (the radios in the game world have the game's own volume control). Once you let go of D-pad left, these buttons go back to the game: switching
weapons, opening the trunk or accelerating never change the song. You can press R2 / L2 several times in a row: the wheel shows each song at once, and the music changes half a second after the
last press. The same works on the radios you find in the game world.

With a **GTA station** playing, a tap of **R2** / **L2** jumps to the next song inside the station (or back to the start
of the current one, then the previous one). **Hold R2 / L2** to move to the next / previous GTA station (one station per hold:
let go and hold again for the next one). A station starts "live",
in the song that would be on the air at that moment, like tuning in a real radio.

With one of **your YouTube playlists** playing, holding R2 / L2 works the same way: it moves to the next / previous
playlist of your account, in the order the page's *My playlists* shows them (you need to be signed in). YouTube's
personal mixes can't be opened by the radio, so they are skipped. Mark the ones you want with the repeat button on
a playlist in *My playlists*: then the wheel only moves through those. With none marked, all of them take part.

With a **podcast** playing, **R2** / **L2** move to the next / previous episode, and the wheel shows the podcast's
cover, its name and the episode.

<div align="center"><img src="docs/images/podcast-en.jpg" width="80%" alt="A podcast on the radio wheel: its cover, the episode, shuffle and L2 / R2"></div>

On the web page, the **song's timeline** shows where it is; drag it to skip ahead or go back. On a GTA station it covers
the song playing inside the station.

<div align="center"><img src="docs/images/web-en.jpg" width="66%" alt="Settings page: San Juan Sounds playing, GTA stations and the queue">&nbsp;<img src="docs/images/web-phone-en.jpg" width="23%" alt="Settings page on a phone"></div>

### Play and control Miami YTRadio from the iFruit phone

The iFruit companion is optional and has its own installer. The station, radio wheel and web controls work with
`miami-ytradio.elf` on its own.

With [FruitBasket 0.2.9](https://github.com/hadobedo/FruitBasket/releases/tag/v0.2.9) and Miami YTRadio
running, send `install-miami_ytradio.elf` once and reopen the iFruit phone. Open **Miami YTRadio** from the app grid.
It shows the current track and its progress. Use the transport buttons to go back, pause or resume, and skip.
Use Left or Right on the **−15 s / +15 s** row to seek and on the volume row to adjust the level.
Press Cross on the shuffle row. Use L1/R1 to switch tabs. In **Cola / Queue**, select a track or use Left and Right
on the first row to page through the list. In **Web**, select **Open controls** to open the existing Miami page in the
PS5 browser for search, playlists and podcasts.

The phone app shares the station, playback and settings with the radio wheel and the existing web page.
Miami YTRadio v2.0 or later provides the playback service.

### Privacy

- Your YouTube session stays **only on the console** (just a renewal token) and renews itself. *Sign out* deletes it
  from the console.
- The settings page never shows your token. Anyone on your local network can open the page and choose what plays, so
  **never expose port 9201 to the Internet**.

## Troubleshooting

| Problem | What to try |
|---|---|
| Nothing loads (search, playlists), or **Connect with YouTube** says "Could not get a code" | Your DNS blocklist is blocking YouTube or Google: see [Nothing loads, or "Could not get a code"](#nothing-loads-or-could-not-get-a-code-check-your-dns-blocklist). |
| The station is not on the wheel | Check the game version (01.002.001). Get in a vehicle and open the wheel: the station is the **last** one. Send the payload again if needed. |
| The station is missing, or the game crashes, when using other mods (frame generation, Patch Manager patches) | Update to Miami YTRadio **v1.0.5** or later and check the [compatibility table](#compatibility-with-other-mods-and-patches). |
| The song changes when switching weapons | Update to **v1.0.5** or later: the buttons now only work on the radio wheel. |
| The settings page doesn't open | Use the exact address from the notification, and make sure the phone or computer is on the same network as the PS5. |
| "Could not play the song" | Try another song. If no song plays, or the error says `resolve`, check your DNS blocklist first: see [Nothing loads, or "Could not get a code"](#nothing-loads-or-could-not-get-a-code-check-your-dns-blocklist). Otherwise YouTube may have changed something on their side. |
| Stations or names get mixed up | If you turned on the old live title (`live_label=1` in `/data/vi-ytm/radio/radio.txt`), set it to `live_label=0` and restart the game. It is no longer needed. |

### Nothing loads, or "Could not get a code": check your DNS blocklist

**This is the most common problem.** If you see any of these, the console can't reach YouTube or Google:

- *Search*, *Podcasts* or *My playlists* stay empty or keep loading.
- Every song fails with "Could not play the song" (often with `resolve` in the error), GTA stations too.
- **Connect with YouTube** shows **"Could not get a code"**.
- No covers show.

**Why it happens:** to keep the console off PSN and away from firmware updates, most jailbreak setups block domains
with a DNS blocklist: nanoDNS on the console, Pi-hole, AdGuard Home or your router's lists. Rules that are too broad,
like a wildcard on `google` or on `googleapis.com`, also block YouTube. The radio only needs these domains:

| Domain (and everything under it) | What breaks if it is blocked |
|---|---|
| `youtube.com` (`music.youtube.com`, `www.youtube.com`) | Search, playlists, podcasts, the song list |
| `googlevideo.com` | The music itself: "Could not play the song" |
| `googleapis.com` (`oauth2.googleapis.com`) | Connecting your account: **"Could not get a code"** |
| `ytimg.com` · `ggpht.com` | Covers |

**How to fix it:**

1. Open the blocklist you use and look for any rule that matches one of these domains, either on its own or through a
   wildcard (`*google*`, `*.googleapis.com`, `*youtube*`...).
   - **Pi-hole / AdGuard Home:** open the query log, filter by your PS5's address and play a song (or press **Connect with YouTube**).
     Every domain from the table that shows as blocked: add it to the allowlist.
   - **nanoDNS or another DNS on the console:** open its config or blocklist (for example `nanodns.ini`) and remove or
     narrow the rules that cover them.
   - **Router blocklists:** the same check.
2. **Keep everything else blocked.** Only allow the domains in the table; don't turn the blocklist off. Sony's update
   servers must stay blocked, or the console could update and lose the jailbreak. The radio never talks to Sony.
3. Try again: play a song, or press **Connect with YouTube** again. If it still fails, restart the console and send the payload again
   (the console may remember the blocked answer for a while).

Your account is optional: if only **Connect with YouTube** fails, search and pasted links still work while you fix it.

From v2.1 on, the radio checks this by itself: the settings page and a notification in the game name the blocked
domains.

Logs are in `/data/vi-ytm/payload.log` (game integration) and `/data/vi-ytm/radio.log` (YouTube and playback).
When you report a problem in an issue, attach both files and say your firmware and which other mods or patches you use.

## Known limitations

- It depends on how YouTube works today. If YouTube changes its services, search or playback can stop working until
  the code is updated.
- Only one game version is supported, because the payload uses that version's memory addresses.
- Long playlists load up to about 1,500 songs with an account (1,000 without one). Music starts with the first page.
- YouTube Music artist mixes can't be loaded.
- Live streams and videos longer than 20 minutes are left out of song search results (podcast episodes play whatever
  their length).
- Without an account, a long podcast may load only about its 100 newest episodes (with one, hundreds). Podcasts that YouTube Music only takes from an
  outside feed (RSS) may not play.
- After restarting the payload, the current song is kept, but it starts from the beginning.

## Building from source

Tested on macOS (Apple Silicon) with Homebrew. You need:

- the [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk);
- the PS5 ports of curl and OpenSSL from [PacBrew](https://github.com/ps5-payload-dev/pacbrew-repo) (v0.40.2);
- the [FFmpeg 7.0.2](https://ffmpeg.org/releases/ffmpeg-7.0.2.tar.xz) source, built audio-only by `tools/build-ffmpeg.sh`;
- LLVM and lld from Homebrew: `brew install llvm lld`.

```bash
PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk FFMPEG_SRC=/path/to/ffmpeg-7.0.2 FFMPEG_MIN=/path/to/ffmpeg-min bash tools/build-ffmpeg.sh
PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk RADIO_PORTS=/path/to/pacbrew FFMPEG_MIN=/path/to/ffmpeg-min bash tools/build.sh
# output: build/miami-ytradio.elf

bash tools/test-host.sh   # tests that run on the computer
```

How it works inside is described, in Spanish, in [docs/TECHNICAL.md](docs/TECHNICAL.md).

To build the optional iFruit app, install the Python dependencies `Pillow` and `numpy`, then run

```sh
git submodule update --init phone/FruitBasket
make -C phone release
```

The installer is `phone/build/install-miami_ytradio.elf`. This build uses the PS5 payload SDK via
`PS5_PAYLOAD_SDK` and the pinned FruitBasket SDK.

## About this project

> [!IMPORTANT]
> **This is a personal hobby project.** I made it for fun, entirely with Claude (AI), building on the
> *Custom radio* work of the VI-Patch project. It is shared **as is, with no warranty**, and **I can't promise to keep
> updating it**. A game, firmware or YouTube update may break it at any time. Use it at your own risk, and save your
> game before trying it.

> [!NOTE]
> **I probably won't update it very often**, because I don't have much free time. Bug reports and ideas are welcome
> as issues, but answers and fixes depend on that time.
>
> **Everyone is free to modify it and make improved versions**, as long as they **give credit** to this project (and
> to the work it builds on) and keep the GPL-3.0 licence.

## Credits and license

Miami YTRadio stands on the work of others:

- the **Custom radio** patch of [VI-Patch](https://github.com/ZiZc3/VI-Patch), by ZiZc3 and its contributors;
- the YouTube client of [ytps5](https://github.com/haasele/ytps5), by BlackBearReloaded;
- the PS5 homebrew community's SDK and ports, and open-source libraries such as FFmpeg, curl, OpenSSL, yyjson and
  QR Code generator.

Details in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Released under the [GPL-3.0](LICENSE).

<sub>Unofficial fan project, not affiliated with or endorsed by any company. All trademarks belong to their respective
owners.</sub>
