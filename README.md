# Active Listening for Rockbox

**Put an album on and actually listen to it.** Synced lyrics that follow the song,
and who is playing, right on your Rockbox player. No phone, no internet.

<p align="center">
  <img src="docs/themes.gif" width="480" alt="Lyrics and credits in six Rockbox themes: AdwaitaPod light and dark, Twist, Themify 2, Spotish and NeonVHS">
</p>

- **Lyrics, line by line.** They scroll with the music. Turn the wheel to browse,
  press Play to jump to a line.
- **Meet the band in the breaks.** When the singing stops, the credits take over:
  who is on guitar, who wrote it, who produced it. The lyrics are back before the
  next line.
- **Looks like your theme.** It picks up the colours and font of the theme you
  already use, light or dark. Or take the colours from the album cover.
- **Your whole library in one go.** One command gets lyrics and credits from
  [LRCLIB](https://lrclib.net) and [MusicBrainz](https://musicbrainz.org) and puts
  them next to your songs. After that everything works offline.
- **Save a moment.** Hold Menu when something gives you goosebumps: the song, time
  and line are written to a text file.
- **Made for albums.** A queue, a title card for each song, and even albums stored
  as one long file are shown song by song.

It runs on the **Aigo Eros Q / K** with the native Rockbox port. Free and open
source.

**Download:** [for Rockbox 4.0](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-4.0.zip) ·
[for development builds `7bb5714` and `8523fca210`](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-dev-7bb5714.zip)

Something not working, or an idea? [Open an issue](https://github.com/alex-potter/rockbox-active-listening/issues).
If you like it, a star helps other Rockbox listeners find it.

## Quick start

1. Unzip the package for your Rockbox version onto the SD card.
2. On the computer: `git clone` this repository, connect the player, and run
   `cli/rblyrics`. It asks a few questions, then gets lyrics and credits.
3. Eject the player, start an album, and open Plugins > Applications >
   active_listening. Press Play to add it to the hold-Menu list.
4. From then on: hold Menu in Now Playing and choose Active Listening. In there,
   hold Play for the credits and press Menu for the queue.

## What is in here

- `plugin/` - the Rockbox plugin, opened from Now Playing
- `cli/rblyrics` - gets lyrics and credits for the albums in your library
- `dist/` - ready-made packages for the player

## 1. Install on the player

Pick the package that matches **System > Rockbox Info > Version** on the player,
and unzip it onto the root of the SD card (it merges into `.rockbox`).

| Version on the player | Package |
|---|---|
| 4.0 | `active-listening-4.0.zip` |
| development builds `7bb5714` and `8523fca210` | `active-listening-dev-7bb5714.zip` |
| anything else | build one, see below |

Copy the `.rockbox` folder to your computer first if you are also changing the
Rockbox version, so that you can go back.

A plugin only loads in the version it was built from; otherwise Rockbox says it
is incompatible. These packages are for the *native* port, not the older hosted
one that runs on top of the stock firmware.

Start an album, then open Plugins > Applications > active_listening once. It
offers to add itself to the list that **holding Menu** opens in Now Playing:
press Play for yes. (Later: *Add to Now Playing* in its menu.) That list has room
for four entries of your choice, so if it is full the last one, normally View
Album Art, makes way. In Rockbox 4.0 the entry is called "Open Plugin".

If you would rather open the lyrics with one click of the wheel, which normally
opens the playlist: Settings > General Settings > What's Playing Screen has the
hotkey setting.

## 2. Get lyrics

Run it and follow the questions:

    cli/rblyrics

It works on a connected player, or on a **music library on your computer** with
no player around: the lyrics files sit next to the songs and come along when you
copy albums over. It asks what to skip and tells you how long it will take
before it starts. The same without questions:

    cli/rblyrics fetch  /path/to/Music      # library folder or the SD card
    cli/rblyrics status /path/to/Music      # coverage per album
    cli/rblyrics copy   ~/Music /path/to/player/Music

The plugin lights up each line as it is sung, with backing vocals, in brackets,
dimmer. Where LRCLIB knows the time of every word the file has it too, for other
players; the plugin does not use it.
Live takes and demos without lyrics of their own get the studio song's words,
untimed.

`copy` brings lyrics and credits prepared on the computer to albums that are already on the
player. Both need the same folder layout; better lyrics are never replaced.

This writes `Song.lrc` (timed) or `Song.txt` (untimed) next to each song. Run it
again at any time: only songs without lyrics are looked up. Lyrics come from the
songs' own tags and from [LRCLIB](https://lrclib.net), which is sent the title,
artist, album and length of each song. Needs Python 3.9+ and `ffprobe` (ffmpeg).

Useful options: `--exclude Audiobooks` (skip folders with that name),
`--dry-run`, `--offline` (tags only), `--upgrade` (retry songs that only have
untimed lyrics, or were saved without word timing), `--force`.

An album stored as one long file with a cue sheet gets one lyrics file, with
each song's timed lyrics moved to its place in the album.

LRCLIB is a free service with a rate limit, so requests are paced: allow about
an hour for 4,500 songs. Answers are kept for 30 days in `~/.cache/rblyrics`, so
an interrupted run carries on where it stopped.

### Credits

    cli/rblyrics credits /path/to/Music     # the guided mode offers this too

Gets who plays, sings, wrote and produced each song from
[MusicBrainz](https://musicbrainz.org), which is sent artist and album names, and
writes an `album.credits` file into each album folder. When only the members of
the band are known, that is what it says. MusicBrainz allows one request a
second and is often busy: a big library can take hours, but it can be stopped
and carried on at any time.

### When you add music

Run `cli/rblyrics` again. It only looks up songs and albums that have nothing yet.

## 3. Listen

![Title card, lyrics line by line, and credits during a break](docs/screens.png)

Start an album, hold Menu in Now Playing, and choose Active Listening.

| Button | Does |
|---|---|
| Wheel | browse the lyrics; returns to the current line after 6 seconds |
| Play | pause; while browsing timed lyrics, jump to the selected line |
| Prev / Next | change song, also within an album stored as one file; hold to seek |
| Menu | the queue: scroll with the wheel, Play switches to a song |
| Hold Play | credits: who plays, sings, wrote and produced |
| Hold Menu | save this moment (song, time, line) to `/listening-moments.txt` |
| Menu, twice | text size, lyrics timing, background, keep screen on |
| Back | back to Now Playing |

The colours and font follow the current theme. *Background* switches to colours
from the album cover, *Text Size* to larger or smaller lettering.

Credits also appear on the title card, and fill the screen during instrumental
breaks until the singing is about to resume. An
album stored as one file is shown song by song once it has credits.

*Lyrics Timing* fixes a song whose lyrics run early or late, and saves the
correction in its `.lrc` file. *Keep Screen On* is on by default; turn it off to
save battery. Chinese, Japanese and Korean lyrics need the Rockbox font package.

## If something does not work

- **It is not in the hold-Menu list**: open the plugin once from Plugins >
  Applications and say yes, or use *Add to Now Playing* in its menu. Rockbox
  saves settings after up to 30 seconds, or when it is switched off normally.
- **"Start an album first"**: the plugin follows what is playing, so start
  something before opening it.
- **"No lyrics for this song"**: LRCLIB has none, or the song's title and artist
  tags do not match. `cli/rblyrics status` shows what each album has.
- **Artist or album still wrong after fixing tags**: Settings > General Settings >
  Database > Update Now.
- **Lyrics early or late**: press Menu twice > *Lyrics Timing*.

## Building for another version

    git clone https://github.com/Rockbox/rockbox.git
    cd rockbox && git checkout VERSION && cd ..
    rockbox/tools/rockboxdev.sh --target=i     # once: the MIPS compiler
    scripts/package.sh rockbox VERSION         # -> dist/active-listening-VERSION.zip

Tests for the command line tool: `python3 -m unittest discover tests`

## Licences

The plugin is GPL v2 or later, like Rockbox (see `LICENSE`). The `*-ActiveListening.fnt`
fonts are converted from Open Sans (Apache License 2.0, see
`fonts/ActiveListening-LICENSE.txt`).

The recording at the top was made in the Rockbox simulator. The covers and the few
lines of lyrics in it belong to their owners, and the themes to their authors.
