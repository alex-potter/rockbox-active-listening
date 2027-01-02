# Active Listening for Rockbox

**Put an album on and actually listen to it.** Synced lyrics that follow the song,
and who is playing, right on your Rockbox player. No phone, no internet.

<p align="center">
  <img src="docs/themes.gif" width="480" alt="Lyrics and credits of eight songs in eight Rockbox themes: AdwaitaPod light and dark, Spotish, Twist, Interpod, Themify 2, NeonVHS and Twist pink">
</p>

- **Lyrics, line by line.** They scroll with the music. Turn the wheel to browse,
  press Play to jump to a line.
- **Meet the band in the breaks.** When the singing stops, the credits take over:
  who is on guitar, who wrote it, where it was recorded, what it samples, whose song
  it was first. The lyrics are back before the next line.
  No credits known? Then you see the album cover.
- **The story behind the song.** Where the title came from, what went wrong in the
  studio, whose baby you can hear crying: a few sentences from Wikipedia, between the
  credits. Songs without lyrics get them too. Want to know more? Press Play twice
  (Select on players with a middle button) to read the whole passage.
- **Something to listen for.** "Listen for the accordion: Krist Novoselic. No other song
  on the album has it." Cues from the credits, in the breaks or on the title card.
  A song without breaks shows them below its first lines. Press Play twice to read what
  that instrument is.
- **Nothing twice.** A story or credit that you have seen does not come back in the next
  song. When all is told, you see the cover.
- **It knows your library.** "Steve Albini also recorded *Yanqui U.X.O.*", or "You have
  the song this one samples": it points out the producers, studios and musicians that
  your albums share, and shows the cover of the other album.
- **A beginning and an end.** An album opens with where it was made and when it came
  out. After the last song you read what became of it: charts, sales, awards.
  Then it shows where to go next: albums of yours that have something in common with
  this one. Flip through the covers with the wheel, and press Play to start one.
- **As much as you like.** Too much to read? Show only the credits, or just the lyrics.
- **Looks like your theme.** It picks up the colours and font of the theme you
  already use, light or dark. Or take the colours from the album cover.
- **Your whole library in one go.** One command gets lyrics and credits from
  [LRCLIB](https://lrclib.net) and [MusicBrainz](https://musicbrainz.org) and puts
  them next to your songs. After that everything works offline.
- **Save a moment.** Hold Menu when something gives you goosebumps: the song, time
  and line are written to a text file.
- **Give something back.** Song without timed lyrics? Tap along on the player, and
  share the timing with everybody who uses LRCLIB.
- **Made for albums.** A queue, a title card for each song, and even albums stored
  as one long file are shown song by song.

Free and open source. If you like it, a star helps other Rockbox listeners find it.

**[1. Put it on your player](#1-put-it-on-your-player)** ·
**[2. Get lyrics](#2-get-lyrics-for-your-music)** ·
**[3. Listen](#3-listen)** ·
[Problems?](#if-something-does-not-work)

## Will it run on my player?

| Player | Rockbox 4.0 | Development build |
|---|---|---|
| Aigo Eros Q / K (native port) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-erosqnative-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-erosqnative-dev-7bb5714.zip) |
| iPod Classic (6th, 7th gen) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipod6g-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipod6g-dev-7bb5714.zip) |
| iPod Video (5th, 5.5th gen) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodvideo-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodvideo-dev-7bb5714.zip) |
| iPod Photo / Color | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodcolor-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodcolor-dev-7bb5714.zip) |
| iPod nano 1st gen | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodnano1g-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodnano1g-dev-7bb5714.zip) |
| iPod nano 2nd gen | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodnano2g-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-ipodnano2g-dev-7bb5714.zip) |
| Sansa Fuze v1 | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansafuze-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansafuze-dev-7bb5714.zip) |
| Sansa Fuze v2 | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansafuzev2-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansafuzev2-dev-7bb5714.zip) |
| Sansa e200 v1 | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansae200-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansae200-dev-7bb5714.zip) |
| Sansa e200 v2 | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansae200v2-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-sansae200v2-dev-7bb5714.zip) |
| FiiO M3K (native port) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-fiiom3k-4.0.zip) | [download](https://github.com/alex-potter/rockbox-active-listening/raw/main/dist/active-listening-fiiom3k-dev-7bb5714.zip) |

**Only the Eros Q has been tried on a real player so far.** The others were tried in
the Rockbox simulator, or share their screen and buttons with one that was. If you
run one of those, [tell me how it goes](https://github.com/alex-potter/rockbox-active-listening/issues),
and keep a copy of your `.rockbox` folder.

The development packages are for builds `7bb5714` and `8523fca210` (December 2026).
A plugin only loads in the version it was made for; for others,
[build it](#building-it-yourself) or open an issue. Players without a wheel, and
black-and-white iPods, are not supported.

Something not working, or an idea? [Open an issue](https://github.com/alex-potter/rockbox-active-listening/issues)
and say which player and which Rockbox version.

## 1. Put it on your player

You need a player that already runs [Rockbox](https://www.rockbox.org).

1. On the player, look at **System > Rockbox Info > Version**.
2. Download the package for your player and that version from the table above.
3. Connect the player and unzip the package onto it, at the top level, where the
   `.rockbox` folder is. Say yes to merging folders. (`.rockbox` may be hidden:
   Ctrl+H on Linux, Cmd+Shift+. on a Mac, View > Hidden items on Windows.)
4. Eject the player and start an album. Then open **Plugins > Applications >
   active_listening**. It offers to add itself to the list in Now Playing: say yes.

"Incompatible version" means that the package is for another Rockbox version.

## 2. Get lyrics for your music

You do this on a computer: Windows, Mac or Linux. A small script goes through your
music and saves a lyrics file next to each song. **Your songs are not changed.**

**First time only:** install Python and ffmpeg.

| | Type this in a terminal |
|---|---|
| Windows | `winget install Python.Python.3.13` and `winget install Gyan.FFmpeg`, then open a new terminal |
| Mac | `brew install python ffmpeg` (needs [Homebrew](https://brew.sh)) |
| Ubuntu, Debian | `sudo apt install python3 ffmpeg` |

**Then:**

1. [Download this project](https://github.com/alex-potter/rockbox-active-listening/archive/refs/heads/main.zip)
   and unzip it.
2. Connect your player.
3. Open a terminal in the unzipped folder and type `python3 cli/rblyrics`
   (on Windows: `py cli/rblyrics`).
4. Answer the questions. It finds your player, tells you how long it will take and
   waits for your OK. Pressing Enter picks the usual answer.

It looks like this:

```
Where is the music?
  1. The player: /media/you/PLAYER/Music
  2. A library on this computer (no player needed)
Choose [1]:

Looking through your music...
12 songs: 0 with timed lyrics, 0 untimed, 0 instrumental, 12 without

This looks up 12 songs, which takes about 1 min.
Start? [Y/n]
  [1/12, 1 min left]         timed               In Utero/06 Dumb.flac
  ...
12 timed

Get album credits and stories too (who plays, who wrote it, and why)? [Y/n]

Done. Eject the player before you unplug it.
```

Allow about an hour for 4,500 songs, because the lyrics service is free and shared.
The credits can take longer. You can stop at any time with Ctrl+C; start it again
and it carries on.

- **Added new music?** Run it again. It only looks up what is missing, and offers to
  add new kinds of credits to albums you did before.
- **Music on the computer too?** Choose your music folder instead of the player.
  The lyrics come along when you copy albums over.
- **On Windows or a Mac?** It is written for them too, but so far only used on Linux.
  Please say so if you hit a snag.
- **What is sent?** Title, artist, album and length of each song to
  [LRCLIB](https://lrclib.net). If you want credits and stories, artist, album and song
  names to [MusicBrainz](https://musicbrainz.org) and [Wikipedia](https://en.wikipedia.org).
  Nothing else.
- **Is this AI?** Not this. It looks things up, and picks sentences
  by simple rules: "accidentally" and "daughter" are good, chart positions are not. So
  now and then it picks a dull or an odd one.

## 3. Listen

![Title card, lyrics line by line, and credits during a break](docs/screens.png)

Start an album. In Now Playing, hold the button that opens the menu, and choose
**Active Listening** ("Open Plugin" in Rockbox 4.0).

| | Eros Q / K | iPod | Sansa Fuze, e200 | FiiO M3K |
|---|---|---|---|---|
| Open it from Now Playing | hold Menu | hold Select | hold Select | hold Select |
| Browse the lyrics | wheel | wheel | wheel | wheel |
| Jump to the selected line | Play | Select | Select | Select |
| Pause | Play | Play | Up | Play |
| Queue; choose a song | Menu; Play | Select; Select | Select; Select | Select; Select |
| Credits | hold Play | hold Play | hold Up | hold Play |
| Save this moment | hold Menu | hold Select | hold Select | hold Select |
| Settings | Menu, twice | hold Menu | hold Down | hold Back |
| Volume | volume buttons | settings > Volume, then wheel | settings > Volume, then wheel | volume buttons |
| Back | Back | Menu | Down | Back |

Previous and Next change the song; hold them to seek. Moments (song, time, line)
are saved in `listening-moments.txt` on the player.

The colours and font follow the current theme. *Background* switches to colours
from the album cover, *Text Size* to larger or smaller lettering.

Credits also appear on the title card, and fill the screen during instrumental
breaks until the singing is about to resume. An album stored as one file is shown
song by song once it has credits.

*In the Breaks* sets what you see when nobody sings: credits and stories, credits only,
or just the lyrics.

*Lyrics Timing* fixes a song whose lyrics run early or late, and saves the
correction in its `.lrc` file. *Keep Screen On* is on by default; turn it off to
save battery. Chinese, Japanese and Korean lyrics need the Rockbox font package.

## Give something back

The lyrics and credits come from people who typed them in for everybody. You can add
to them, just by listening.

**Time the lyrics of a song.** Some songs only have lyrics without timing: they drift
by slowly and no line lights up. To fix one:

1. On the player, open the song in Active Listening, then the settings, and choose
   **Tap Along**. The song starts from the beginning.
2. Press **Play** when a line starts (**Select** on players with a middle button).
   Press **Next** when the singing stops for a while. Made a mistake? **Previous**
   goes back one line and a few seconds.
3. After the last line, press the button once more to save. Play the song again: do the
   lines light up at the right time?
4. Connect the player to the computer and run `python3 cli/rblyrics share FOLDER`, or
   just the script as always. It shows each song you timed and asks before it publishes
   it on [LRCLIB](https://lrclib.net). No account needed, and your name is not sent.

It also works for songs whose timing is wrong all over. The old file is kept as
`Song.lrc.old`. (If a song is just early or late, use *Lyrics Timing*.)

**Missing or wrong credits?** Add them on [MusicBrainz](https://musicbrainz.org), with
a free account. One of the first lines of `album.credits` in the album folder has the
link to the right page. Your change comes along when you run
`python3 cli/rblyrics credits --force FOLDER` about a month later, or sooner if you
delete `~/.cache/rblyrics`.

## If something does not work

- **The script does not find the player**: open the player in your file manager
  first. Or choose the folder yourself: type its path at the first question.
- **"ffprobe is missing"**: install ffmpeg, see step 2, and open a new terminal.
- **"No lyrics for this song"**: LRCLIB has none, or the song's title and artist
  tags do not match. `python3 cli/rblyrics status FOLDER` shows what each album has.
- **Lyrics early or late**: *Lyrics Timing* in the settings. Many songs like that?
  See `sync` under [More about the script](#more-about-the-script).
- **Active Listening is not in the list in Now Playing**: open it once from
  Plugins > Applications and say yes, or use *Add to Now Playing* in its settings.
  The list has room for four entries of your choice; if it is full, the last one
  makes way. Rockbox saves settings after up to 30 seconds.
- **"Start an album first"**: it follows what is playing, so start something first.
- **Artist or album still wrong after fixing tags**: Settings > General Settings >
  Database > Update Now.

## More about the script

    python3 cli/rblyrics fetch   FOLDER            # lyrics, without questions
    python3 cli/rblyrics credits FOLDER            # who plays, sings, wrote, produced...
    python3 cli/rblyrics status  FOLDER            # what each album has
    python3 cli/rblyrics copy    LIBRARY PLAYER    # bring lyrics to albums already there
    python3 cli/rblyrics share   FOLDER            # publish the lyrics you timed
    python3 cli/rblyrics sync    FOLDER            # fix lyrics that run early or late

- `fetch` writes `Song.lrc` (timed) or `Song.txt` (untimed). Lyrics in the song's own
  tags are used too. Options: `--exclude Audiobooks` (skip folders with that name),
  `--dry-run`, `--offline` (tags only), `--upgrade` (try again for timed lyrics),
  `--force`.
- `sync` is for lyrics that run early or late because they were timed to another
  edition of the album. It listens to a few short parts of each song, compares the words
  with the lyrics, and if all lines are off by the same 0.7 seconds or more, it puts that in the
  `[offset:]` tag of the `.lrc` file. Before it changes
  a song it listens to all of it. Songs it is not sure about stay as they are, and that can
  be half of them or more.
  This is the only part that uses AI: [faster-whisper](https://github.com/SYSTRAN/faster-whisper),
  a speech recogniser that runs on your own computer and sends nothing anywhere. It is
  optional, and you install it yourself; `sync` tells you how. `--dry-run` only shows
  what it would do.
- `credits` writes an `album.credits` file into each album folder: players, writers,
  producers, studios, samples, and the original artist of a cover. When only the
  members of the band are known, that is what it says. `--upgrade` adds what is new to
  files from an earlier version.
- Run `credits` on the whole library, not on one album: at the end it compares all
  albums with each other, without internet, and notes what they have in common.
- The passages around the stories are in `album.stories`, next to `album.credits`.
- The stories are sentences from English Wikipedia
  ([CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)). The first line of
  `album.credits` links to the articles they come from. Do not like one? Delete its
  `story` line.
- The credits are as good as [MusicBrainz](https://musicbrainz.org), which anyone can
  edit. Something wrong or missing? Fix it there, and everybody has it. For covers it
  leaves the original artist out when that is not clear, but old folk and blues songs
  can still be wrong.
- `copy` needs the same folder layout in both places, and never replaces better lyrics.
- An album stored as one long file with a cue sheet gets one lyrics file, with each
  song's lyrics at its place in the album.
- Live takes and demos without lyrics of their own get the studio song's, untimed.
- Answers are kept for 30 days in `~/.cache/rblyrics`.

## Building it yourself

For another Rockbox version, or to work on it:

    git clone https://github.com/Rockbox/rockbox.git
    cd rockbox && git checkout VERSION && cd ..
    rockbox/tools/rockboxdev.sh --target=a     # once: the compiler (Eros Q, M3K: --target=i)
    scripts/package.sh rockbox VERSION PLAYER  # PLAYER as in tools/configure, e.g. ipod6g

The plugin is `plugin/active_listening.c`. Tests for the script:
`python3 -m unittest discover tests`

The plugin and the script were written with AI (Claude), directed and tested by a
human who wanted to listen to albums.

## Thanks

- **Lrcplayer** by Teruaki Kawashima has shown synced lyrics on Rockbox since
  2008-2009. It comes with Rockbox, runs on far more players, and can do things this
  plugin does not, such as lyrics from MP3 tags and word by word. The `.lrc` files that
  the script saves work in it too (set its Encoding to UTF-8 for accents).
- **[faster-whisper](https://github.com/SYSTRAN/faster-whisper)** and OpenAI's Whisper
  model, which `sync` uses to hear where the lines start.
- **LRCLIB**, **MusicBrainz** and **Wikipedia**, and everybody who contributes to them.
- The **Rockbox** developers, and the makers of its themes.

## Licences

The plugin is GPL v2 or later, like Rockbox (see `LICENSE`). The `*-ActiveListening.fnt`
fonts are converted from Open Sans (Apache License 2.0, see
`fonts/ActiveListening-LICENSE.txt`).

The recording at the top was made in the Rockbox simulator. The covers and the few
lines of lyrics in it belong to their owners, and the themes to their authors.
