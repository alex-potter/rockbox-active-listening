# Active Listening for Rockbox

Follow the lyrics of an album as it plays, on the Aigo Eros Q / K.

![Title card, lyrics lighting up word by word, and credits](docs/screens.png)

- `plugin/` - the Rockbox plugin, opened from Now Playing
- `cli/rblyrics` - gets lyrics for the albums in your library
- `dist/` - ready-made packages for the player

## 1. Install on the player

Pick the package that matches **System > Rockbox Info > Version** on the player,
and unzip it onto the root of the SD card (it merges into `.rockbox`).

| Version on the player | Package |
|---|---|
| 4.0 | `active-listening-4.0.zip` |
| development builds `7bb5714` and `8523fca210` | `active-listening-dev-7bb5714.zip` |
| anything else | build one, see below |

A plugin only loads in the version it was built from; otherwise Rockbox says it
is incompatible. These packages are for the *native* port, not the older hosted
one that runs on top of the stock firmware.

Start an album, then open Plugins > Applications > active_listening once. It
offers to put itself on the Now Playing hotkey, which on the Eros Q is the
**wheel**: press Play for yes. (Later: *Open With the Wheel* in its menu.)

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

Where LRCLIB knows the time of every word, the file has it too, and the plugin
lights up each word as it is sung. (Backing vocals, in brackets, are dimmer.)
Live takes and demos without lyrics of their own get the studio song's words,
untimed.

`copy` brings lyrics prepared on the computer to albums that are already on the
player. Both need the same folder layout; better lyrics are never replaced.

This writes `Song.lrc` (timed) or `Song.txt` (untimed) next to each song. Run it
again at any time: only songs without lyrics are looked up. Lyrics come from the
songs' own tags and from [LRCLIB](https://lrclib.net), which is sent the title,
artist, album and length of each song. Needs Python 3.9+ and `ffprobe` (ffmpeg).

Useful options: `--exclude Audiobooks` (skip folders with that name),
`--dry-run`, `--offline` (tags only), `--upgrade` (retry songs that only have
untimed lyrics), `--force`.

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

## 3. Listen

Start an album, then turn the wheel one click in Now Playing.

| Button | Does |
|---|---|
| Wheel | browse the lyrics; returns to the current line after 6 seconds |
| Play | pause; while browsing timed lyrics, jump to the selected line |
| Prev / Next | change track; hold to seek |
| Hold Play | credits: who plays, sings, wrote and produced |
| Hold Menu | save this moment (song, time, line) to `/listening-moments.txt` |
| Menu | text size, lyrics timing, background, keep screen on |
| Back | back to Now Playing |

The colours and font follow the current theme. *Background* switches to colours
from the album cover, *Text Size* to larger or smaller lettering.

Credits also appear on the title card and during long instrumental breaks. An
album stored as one file is shown song by song once it has credits.

*Lyrics Timing* fixes a song whose lyrics run early or late, and saves the
correction in its `.lrc` file. *Keep Screen On* is on by default; turn it off to
save battery. Chinese, Japanese and Korean lyrics need the Rockbox font package.

## Building for another version

    git clone https://github.com/Rockbox/rockbox.git
    cd rockbox && git checkout VERSION && cd ..
    rockbox/tools/rockboxdev.sh --target=i     # once: the MIPS compiler
    scripts/package.sh rockbox VERSION         # -> dist/active-listening-VERSION.zip

Tests for the command line tool: `python3 -m unittest discover tests`

## Licences

The plugin is GPL v2 or later, like Rockbox (see `LICENSE`). The `*-ActiveListening.fnt` fonts
are converted from Open Sans (Apache License 2.0, see
`fonts/ActiveListening-LICENSE.txt`).
