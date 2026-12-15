# Changelog

## v2.1

- **Miami YTRadio in the iFruit phone.** The optional FruitBasket app shows the current track and progress.
  Go back, pause or resume, skip, seek in 15-second steps, adjust volume, toggle shuffle and pick tracks from the queue.
- **Full web controls from iFruit.** Open the existing Miami YTRadio web page in the PS5 browser from the app.
  The phone, web page and radio wheel control the same playback.

## v2.0

### 🎧 Podcasts

- **Podcasts play like a station.** A new *Podcasts* tab on the page searches YouTube Music podcasts; tap one and it
  plays on the radio. A YouTube Music podcast link (or a playlist of its episodes) pasted in *Paste a link* works too.
- 🖼️ **The podcast's cover on the wheel**, with the podcast's name and the episode playing under it.
- ⏭️ **R2 / L2 change episode**, on the wheel and with *Next* / *Previous* on the page. With shuffle off the episodes
  play in order; with it on, R2 picks a random one.
- 📋 **The queue lists the episodes** ("20 episodes" instead of "20 songs"), and the radio remembers the episode you
  were on after restarting the game.

### 🌐 Language

- **The radio speaks the game's language.** The wheel texts (Shuffle, Previous / Next, Volume), the page and the
  notifications follow the language set in the game instead of the console's: a console in English with the game in
  Spanish shows *Aleatorio* and *Siguiente*. Until you first open the radio wheel in a session the console's language
  is used.

### 🛠️ Fixes

- 🖼️ **The station's picture comes back after the game restarts** (or reloads, for example after changing the game's
  language): the wheel showed the default icon until you changed station.
- 🔔 **Song notifications on GTA stations**: with *Song notifications* on, a GTA station now announces every song,
  including the one it starts on and every song picked with shuffle (before, only some songs showed up).

## v1.0.6

### 📻 On the radio wheel

- **It behaves like a real radio station.** The music keeps playing when you are not listening: get out of the car
  for ten minutes and, when you tune in again, the song has moved on instead of waiting where you left it. Pausing the
  game pauses it too.
- 🖼️ **The station shows its own picture.** The wheel icon follows what is playing: the cover of your playlist, or the
  picture of the GTA station. It changes as soon as you pick another one, and shows the next time you open the wheel.
- 🎙️ **Stations from other games.** A new *GTA Radios* tab on the page plays full radio stations of GTA Vice City,
  San Andreas, IV and V, with their DJs and ads, from recordings published on YouTube. Long recordings (hours) play,
  and the wheel and the page show the song really playing inside the station at each moment. A tap of R2 / L2 changes
  the song inside the station and holding R2 / L2 changes the station; each station starts "live", like tuning in a
  real radio.
- 🔁 **Holding R2 / L2 on your playlists too.** With one of your YouTube playlists playing, holding R2 / L2 moves to
  the next / previous playlist of your account, just like it changes station on a GTA station. One station or
  playlist per hold; while you choose, the wheel shows its name at once and "Loading…" until it plays. Playlists
  YouTube won't open (its personal mixes) are skipped.
- ⏭️ **Next / previous on the page work like the wheel on a GTA station:** they move between the songs inside the
  station instead of jumping to another station, and "Up next" shows the station's next song. The queue lists the
  station's songs (tap one to jump to it), with the stations coming after it below.
- 🏷️ **The station name stays up to date**, also after loading a playlist from the page.
- ♥ **Like.** Hold □ Square on the wheel, or tap the heart on the page, to add the song to your Liked Music.

### 🌐 On the web page

- 📋 **The queue always in view.** On a computer it is a panel beside everything else; on a phone it comes right after
  "Now playing". The song playing and the next one are marked, it follows the song by itself, and it can be searched
  (handy in long playlists). "Now playing" also shows what comes next, and loading a playlist shows it is on its way.
- 🎙️ **GTA stations up front.** A row of well-known GTA stations now opens the "What do you want to hear?" card:
  chips filter it by game, tap a station to tune in, or *See all* for the full list. Every GTA from III to V now
  has all its stations: 105 in all across 8 games (GTA III, Liberty City Stories, Vice City Stories and Chinatown
  Wars join Vice City, San Andreas, IV and V), including the talk stations, the Episodes from Liberty City ones and
  the GTA Online ones. On a talk station the page shows the show
  playing.
- 🔀 **Shuffle inside a GTA station.** With shuffle on, a station plays its songs in random order: *Next*, R2 and
  the end of each song jump to a random song of the same station, and "Up next" and the queue show which one.
- ⏱️ **Song timeline.** See where the song is and drag to skip ahead or go back.
- 🔀 **Queue and history.** Move songs up or down, remove them, put a search result next, and see the last 50 songs.
- ♾️ **Endless radio.** When the queue ends, the radio carries on with similar songs (or other stations) instead of
  starting over. It can be turned off on the page.
- 🔔 **Song notifications** (optional): a console notification with each new song.

### ⚙️ Playback

- ⏯️ **Picks up where it was.** After a restart the song goes on from the same point, not from the beginning.
- ⚡ **Songs start faster** and recover better when YouTube refuses a link; age-restricted songs play through your
  account when you are signed in.
- ⏭️ **Songs that can't be played are skipped.** Age-restricted, removed or blocked songs no longer stop the radio:
  it moves on to the next one. Before, if the radio stopped on one of those, it stayed silent even after restarting
  the console, until the settings were deleted (#13).
- 💾 **Settings survive a console crash.** They are written to disk before being replaced, so a crash at the wrong
  moment no longer leaves the radio starting empty.
- ℹ️ **Clear message on unsupported game versions** (#12) instead of the radio silently not appearing.

## v1.0.5

- 🎮 **Switching weapons no longer changes the song** (#10). L2 / R2 and Square only work on the radio wheel while you
  hold D-pad left, so the weapon wheel, the trunk and pressing R2 to accelerate as the wheel closes leave the music alone.
- 🧩 **Works together with frame generation (ps5-mvfg) and Patch Manager patches.** The station no longer goes missing
  when other mods use the same part of the game's memory: the radio now finds a free spot on its own.
- 🛠️ **Fixed the console shutting down when closing the game** with the radio playing.
- 🔊 **Fixed the music suddenly getting very loud and distorted** for a moment.
- 🎚️ **Volume from the wheel.** In a vehicle or with headphones, press **△ Triangle** on the radio wheel to switch
  between low, medium and high volume, shown under Previous | Next. The radios in the game world keep the game's own
  volume control.

## v1.0.4

- 📻 **Works on the radios in the game world.** The radios you find around the map now play the station with the
  song, the artist and the controls, just like the radio wheel.
- 🔀 **Shuffle.** Plays the playlist in random order, with no repeats. Turn it on from the settings page or with
  **□ Square** on the wheel, which shows whether it is on.
- 🎵 **Looks like the game's own stations.** The playlist name on top, the song and artist below in the smaller font,
  and the L2 / R2 controls underneath. The text changes at once when you press R2 or L2.
- 🛠️ **Fixed crashes when changing songs.** The game could close when skipping songs, or on its own after a while.
- The **Copy** button for the YouTube sign-in code works again.

## v1.0.3

- Works together with the **Gyro aim** and **No clothing** patches from Patch Manager.
- VI-Patch compatibility table in the README.

## v1.0.2

- Starts on firmware that lacks `sceAppInstUtil` (for example 13.40).

## v1.0.1

- Startup and error notifications.
- Audio-only FFmpeg: the payload went from 35.6 MB to 10.7 MB.

## v1.0.0

- First public release.
